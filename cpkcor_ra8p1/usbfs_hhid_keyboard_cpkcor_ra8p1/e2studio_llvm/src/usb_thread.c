/* Composite HID pipe handling adapted from the Renesas USB HHID example.
 * Copyright (c) 2026 Renesas Electronics Corporation and/or its affiliates
 * SPDX-License-Identifier: BSD-3-Clause
 */

/*================================== INCLUDES =====================================================*/

#include <inttypes.h>
#include <stdbool.h>
#include <string.h>

#include "hal_data.h"
#include "i2c.h"
#include "r_usb_typedef.h"
#include "r_usb_extern.h"
#include "usb_hid_code.h"
#include "usb_thread.h"

#include "fusb303b/fusb303b.h"
#include "utils/log.h"

/*================================== MACROS =======================================================*/

#define BOOT_PROTOCOL            0U
#define CONFIG_HEADER_SIZE       9U
#define CTRL_RETRY_DELAY_MS      10U
#define DESCRIPTOR_BUFFER_SIZE   1024U
#define DEVICE_DESCRIPTOR_SIZE   18U
#define ENDPOINT_DESCRIPTOR_SIZE 7U
#define HID_OUTPUT_REPORT_ID0    0x0200U
#define HID_READ_BUFFER_SIZE     64U
#define KEYBOARD_REPORT_SIZE     8U
#define MAX_HID_CHANNELS         2U
#define MOUSE_REPORT_SIZE        3U

#define KEY_CAPS_LOCK   HID_BP_KEYBOARD_CAPS_LOCK
#define KEY_ERROR_LAST  0x03U
#define KEY_FIRST_SLOT  2U
#define KEY_NUM_LOCK    HID_BP_KEYPAD_NUM_LOCK_AND_CLEAR
#define KEY_SCROLL_LOCK HID_BP_KEYBOARD_SCROLL_LOCK

#define KBD_LED_CAPS_LOCK   0x02U
#define KBD_LED_NUM_LOCK    0x01U
#define KBD_LED_SCROLL_LOCK 0x04U

#define SET_IDLE     (USB_HID_SET_IDLE | USB_HOST_TO_DEV | USB_CLASS | USB_INTERFACE)
#define SET_PROTOCOL (USB_HID_SET_PROTOCOL | USB_HOST_TO_DEV | USB_CLASS | USB_INTERFACE)
#define SET_REPORT   (USB_HID_SET_REPORT | USB_HOST_TO_DEV | USB_CLASS | USB_INTERFACE)

#define NOTIFY_CABLE          (1U << 0)
#define NOTIFY_QUEUE_OVERFLOW (1U << 2)
#define NOTIFY_USB_EVENT      (1U << 1)

#ifndef __USB_THREAD_DEBUG
#define __USB_THREAD_DEBUG 0
#endif

#if __USB_THREAD_DEBUG
#define LOGD(msg, ...) LOG_D(__FUNCTION__, msg, ##__VA_ARGS__)
#define LOGI(msg, ...) LOG_I(__FUNCTION__, msg, ##__VA_ARGS__)
#define LOGW(msg, ...) LOG_W(__FUNCTION__, msg, ##__VA_ARGS__)
#define LOGE(msg, ...) LOG_E(__FUNCTION__, msg, ##__VA_ARGS__)
#else
#define LOGD(msg, ...)
#define LOGI(msg, ...)
#define LOGW(msg, ...)
#define LOGE(msg, ...)
#endif

/*================================== TYPES ========================================================*/

typedef enum e_descriptor_state {
	DESCRIPTOR_NONE,
	DESCRIPTOR_DEVICE,
	DESCRIPTOR_CONFIG_HEADER,
	DESCRIPTOR_CONFIG_BODY
} descriptor_state_t;

/* Control request of a device that is currently in flight (one at a time per device) */
typedef enum e_ctrl_request {
	CTRL_NONE,
	CTRL_GET_DESCRIPTOR,
	CTRL_SET_PROTOCOL,
	CTRL_SET_IDLE,
	CTRL_SET_REPORT
} ctrl_request_t;

/* FSP owns the callback arguments. Copy only the fields defined for each event. */
typedef struct {
	uint32_t event;
	uint32_t status;
	uint32_t data_size;
	uint16_t request_type;
	uint8_t device_address;
	uint8_t pipe;
	uint8_t fallback_interface;
	bool fallback_boot;
} hhid_event_t;

/* One boot HID interface of a device */
typedef struct st_hid_channel {
	uint8_t type;      /* USB_HID_KEYBOARD or USB_HID_MOUSE */
	uint8_t interface; /* bInterfaceNumber */
	uint8_t pipe;      /* Interrupt IN pipe */
	bool extra_pipe;   /* true: pipe configured by this application, false: FSP HHID pipe */
	bool enabled;
	bool reading;
	bool read_retry;
	uint16_t max_packet;
	uint32_t read_size;
	uint8_t endpoint[ENDPOINT_DESCRIPTOR_SIZE];
} hid_channel_t;

/* State of one connected HID device, indexed by its USB device address */
typedef struct st_hid_device {
	uint8_t read_buf[MAX_HID_CHANNELS][HID_READ_BUFFER_SIZE] BSP_ALIGN_VARIABLE(4);
	uint8_t descriptor[DESCRIPTOR_BUFFER_SIZE] BSP_ALIGN_VARIABLE(4);
	uint32_t setup_data;
	uint32_t led_data; /* SET_REPORT data stage; byte 0 = LED bits */
	uint8_t fallback_interface;
	bool fallback_boot;
	bool in_use;
	uint8_t address;
	descriptor_state_t descriptor_state;
	uint16_t config_length;
	uint16_t descriptor_request_length;
	hid_channel_t channels[MAX_HID_CHANNELS];
	uint8_t channel_count;
	ctrl_request_t ctrl_pending;
	uint8_t ctrl_channel;
	bool setup_running;
	uint8_t setup_step; /* Step 2n: SET_PROTOCOL of channel n, step 2n+1: SET_IDLE (keyboard only) */
	bool retry;         /* A request returned BUSY; it is submitted again after a delay */
	bool led_dirty;
	uint8_t kbd_leds;
	uint8_t kbd_prev[KEYBOARD_REPORT_SIZE];
} hid_device_t;

_Static_assert(HHID_MAX_DEVICE_ADDRESS == USB_MAXDEVADDR, "Check address mapping when updating FSP");
_Static_assert(HID_READ_BUFFER_SIZE <= sizeof(((USB_HID_QueueContentType *)0)->data), "Report exceeds queue payload");

extern uint8_t *g_p_usb_hhid_interface_table[USB_NUM_USBIP];

EventGroupHandle_t g_usb_thread_event;
QueueHandle_t g_usb_data_queue;
TaskHandle_t g_usb_thread_handle;

static USB_THREAD_ParamType *s_thread_param;
static QueueHandle_t s_usb_event_queue;
static hid_device_t s_devices[HHID_MAX_DEVICE_ADDRESS + 1];

static hid_device_t *device_get(uint8_t device_address);
static hid_channel_t *channel_find_by_type(hid_device_t *p_dev, uint8_t type);
static void channels_from_fsp(hid_device_t *p_dev);
static fsp_err_t hid_class_request(hid_device_t *p_dev, uint16_t request, uint16_t value, uint8_t interface,
                                   uint16_t length, void *p_data);
static void hid_setup_next(hid_device_t *p_dev);
static void keyboard_leds_send(hid_device_t *p_dev);
static fsp_err_t request_descriptor(hid_device_t *p_dev, uint8_t type, uint16_t length);
static uint8_t usb_hhid_default_in_pipe_get(uint8_t device_address);
static fsp_err_t usb_hhid_extra_in_pipe_open(uint8_t device_address, const uint8_t *p_endpoint_desc, uint8_t *p_pipe);
static fsp_err_t usb_hhid_extra_in_pipe_read(uint8_t pipe, uint8_t *p_buf, uint32_t size);
static void device_retry(hid_device_t *p_dev);
static void descriptor_submit(hid_device_t *p_dev);
static void descriptor_complete(hid_device_t *p_dev, uint32_t status, uint32_t data_size);
static void channels_from_config(hid_device_t *p_dev, uint32_t length);
static void hid_start(hid_device_t *p_dev);
static hid_channel_t *channel_find_by_pipe(hid_device_t *p_dev, uint8_t pipe);
static bool keyboard_locks_update(hid_device_t *p_dev, const uint8_t *p_report);
static bool hid_keyboard_is_phantom(const uint8_t *p_report);
static bool hid_keyboard_has_key(const uint8_t *p_report, uint8_t code);
static void hid_read_start(hid_device_t *p_dev, hid_channel_t *p_channel);
static void update_attach_bits(void);
static void hid_read_complete(hid_device_t *p_dev, const hhid_event_t *event);
static void hid_request_complete(hid_device_t *p_dev, const hhid_event_t *event);
static void usb_handle_event(const hhid_event_t *event);

void USB_Thread(void *param)
{
	bool opened = false;
	uint32_t notifications = NOTIFY_CABLE;
	TickType_t last_retry = 0;
	const TickType_t retry_delay = pdMS_TO_TICKS(CTRL_RETRY_DELAY_MS) ? pdMS_TO_TICKS(CTRL_RETRY_DELAY_MS) : 1;

	s_thread_param = param;
	g_usb_thread_event = xEventGroupCreate();
	g_usb_data_queue = xQueueCreate(USB_THREAD_DATA_QUEUE_LEN, sizeof(USB_HID_QueueContentType));
	s_usb_event_queue = xQueueCreate(USB_EVENT_MAX, sizeof(hhid_event_t));
	if (!g_usb_thread_event || !g_usb_data_queue || !s_usb_event_queue || !s_thread_param ||
	    !s_thread_param->i2c_device || !s_thread_param->i2c_sem) {
		LOGE("USB thread initialization failed");
		goto exit;
	}

	fsp_err_t err = R_ICU_ExternalIrqOpen(g_external_irq24.p_ctrl, g_external_irq24.p_cfg);
	if (err == FSP_SUCCESS) {
		err = R_ICU_ExternalIrqEnable(g_external_irq24.p_ctrl);
	}
	if (err == FSP_SUCCESS) {
		err = FUSB303B_Init();
	}
	if (err == FSP_SUCCESS) {
		err = R_USB_Callback(USBFS_HHID_Callback);
	}
	if (err != FSP_SUCCESS) {
		LOGE("USB initialization failed: 0x%X", err);
		goto exit;
	}

	while (true) {
		if (notifications & (NOTIFY_CABLE | NOTIFY_QUEUE_OVERFLOW)) {
			FUSB303_Status status;
			FUSB303B_Check(&status);
			bool cable_attached = status.attached && status.type == DETECT_TYPE_SOURCE;
			if (notifications & NOTIFY_QUEUE_OVERFLOW) {
				LOGE("USB event queue overflow");
			}
			if (opened && (!cable_attached || (notifications & NOTIFY_QUEUE_OVERFLOW))) {
				R_USB_VbusSet(g_usbfs_hhid_basic.p_ctrl, USB_OFF);
				err = R_USB_Close(g_usbfs_hhid_basic.p_ctrl);
				if (err != FSP_SUCCESS) {
					LOGE("R_USB_Close failed: 0x%X", err);
					break;
				}
				opened = false;
				memset(s_devices, 0, sizeof(s_devices));
				update_attach_bits();
				xQueueReset(s_usb_event_queue);
				/* Recheck the live CC state after acknowledging a latched detach. */
				xTaskNotify(g_usb_thread_handle, NOTIFY_CABLE, eSetBits);
			}
			if (!opened && cable_attached) {
				R_USB_VbusSet(g_usbfs_hhid_basic.p_ctrl, USB_ON);
				err = R_USB_Open(g_usbfs_hhid_basic.p_ctrl, g_usbfs_hhid_basic.p_cfg);
				if (err != FSP_SUCCESS) {
					R_USB_VbusSet(g_usbfs_hhid_basic.p_ctrl, USB_OFF);
					LOGE("R_USB_Open failed: 0x%X", err);
					break;
				}
				opened = true;
			}
		}
		hhid_event_t event;
		while (xQueueReceive(s_usb_event_queue, &event, 0) == pdPASS) {
			if (opened) {
				usb_handle_event(&event);
			}
		}

		TickType_t now = xTaskGetTickCount();
		bool retry_due = (now - last_retry) >= retry_delay;
		bool retry_pending = false;
		for (unsigned i = 1; i <= HHID_MAX_DEVICE_ADDRESS; i++) {
			hid_device_t *device = &s_devices[i];
			if (device->in_use && device->retry) {
				if (retry_due) {
					device_retry(device);
				}
				retry_pending |= device->retry;
			}
		}
		if (retry_due) {
			last_retry = now;
		}
		notifications = 0;
		xTaskNotifyWait(0, UINT32_MAX, &notifications, retry_pending ? retry_delay : portMAX_DELAY);
	}

exit:
	R_ICU_ExternalIrqDisable(g_external_irq24.p_ctrl);
	if (g_usb_thread_event) {
		xEventGroupSetBits(g_usb_thread_event, USB_THREAD_MSG_ERROR_EXIT);
	}
	if (opened) {
		/* Close failed. The FSP callback can still notify this task. */
		vTaskSuspend(NULL);
	}
	vTaskDelete(NULL);
}

uint32_t FUSB303B_Read(uint8_t reg, uint8_t *data, uint8_t length)
{
	uint32_t err;
	I2C_WRMemParamType param;

	param.slave = FUSB303B_ADDR;
	param.mem_addr = reg;
	param.mem_width = 8;
	param.data = data;
	param.length = length;

	xSemaphoreTake(s_thread_param->i2c_sem, portMAX_DELAY);
	err = I2C_ReadMem(s_thread_param->i2c_device, &param);
	if (err == FSP_SUCCESS) {
		err = I2C_WaitOperation(s_thread_param->i2c_device, I2C_OP_ALL, 100);
	}
	xSemaphoreGive(s_thread_param->i2c_sem);

	return err;
}

uint32_t FUSB303B_Write(uint8_t *data, uint8_t length)
{
	uint32_t err;
	I2C_WRMemParamType param;

	param.slave = FUSB303B_ADDR;
	param.data = data;
	param.length = length;

	xSemaphoreTake(s_thread_param->i2c_sem, portMAX_DELAY);
	err = I2C_Write(s_thread_param->i2c_device, &param);
	if (err == FSP_SUCCESS) {
		err = I2C_WaitOperation(s_thread_param->i2c_device, I2C_OP_TX_DONE, 100);
	}
	xSemaphoreGive(s_thread_param->i2c_sem);

	return err;
}

void ExternalIRQ_Callback(external_irq_callback_args_t *p_args)
{
	BaseType_t woken = pdFALSE;
	if (p_args->channel == 24) {
		xTaskNotifyFromISR(g_usb_thread_handle, NOTIFY_CABLE, eSetBits, &woken);
		portYIELD_FROM_ISR(woken);
	}
}

void USBFS_HHID_Callback(usb_event_info_t *event, usb_hdl_t hdl, usb_onoff_t on_off)
{
	(void)hdl;
	(void)on_off;
	hhid_event_t message = {.event = event->event};
	switch (event->event) {
	case USB_STATUS_CONFIGURED: {
		const uint8_t *interface = g_p_usb_hhid_interface_table[g_usbfs_hhid_basic_cfg.module_number];
		if (interface && interface[0] >= 9 && interface[5] == USB_IFCLS_HID && interface[6] == 1) {
			message.fallback_boot = true;
			message.fallback_interface = interface[2];
		}
		break;
	}
	case USB_STATUS_READ_COMPLETE:
		message.pipe = event->pipe;
		message.status = event->status;
		message.data_size = event->data_size;
		break;
	case USB_STATUS_REQUEST_COMPLETE:
		message.request_type = event->setup.request_type;
		message.status = event->status;
		message.data_size = event->data_size;
		break;
	case USB_STATUS_DETACH:
	case USB_STATUS_NOT_SUPPORT:
		break;
	default:
		return;
	}
	if (event->event != USB_STATUS_NOT_SUPPORT) {
		message.device_address = event->device_address;
	}
	uint32_t notification =
	    xQueueSend(s_usb_event_queue, &message, 0) == pdPASS ? NOTIFY_USB_EVENT : NOTIFY_QUEUE_OVERFLOW;
	xTaskNotify(g_usb_thread_handle, notification, eSetBits);
}

/*================================== Private Functions ============================================*/

static hid_device_t *device_get(uint8_t device_address)
{
	return ((0U != device_address) && (device_address <= HHID_MAX_DEVICE_ADDRESS)) ? &s_devices[device_address] : NULL;
}

static hid_channel_t *channel_find_by_type(hid_device_t *p_dev, uint8_t type)
{
	for (uint32_t i = 0; i < p_dev->channel_count; i++) {
		if (p_dev->channels[i].enabled && (p_dev->channels[i].type == type)) {
			return &p_dev->channels[i];
		}
	}

	return NULL;
}

static void channels_from_fsp(hid_device_t *p_dev)
{
	uint8_t type = USB_HID_OTHER;
	uint16_t max_packet = 0;

	fsp_err_t err = R_USB_HHID_TypeGet(&g_usbfs_hhid_basic_ctrl, &type, p_dev->address);
	if (err != FSP_SUCCESS) {
		LOGE("R_USB_HHID_TypeGet() failed: 0x%X", err);
		return;
	}
	if ((USB_HID_KEYBOARD != type) && (USB_HID_MOUSE != type)) {
		LOGE("Unsupport HID interface protocol: %" PRIu32, type);
		return;
	}

	err = R_USB_HHID_MaxPacketSizeGet(&g_usbfs_hhid_basic_ctrl, &max_packet, USB_HID_IN, p_dev->address);
	if (err) {
		LOGE("R_USB_HHID_MaxPacketSizeGet() failed: 0x%X", err);
		return;
	}

	hid_channel_t *p_channel = &p_dev->channels[p_dev->channel_count++];
	p_channel->type = type;
	p_channel->interface = p_dev->fallback_interface;
	p_channel->extra_pipe = false;
	p_channel->enabled = true;
	p_channel->max_packet = max_packet;
}

static fsp_err_t hid_class_request(hid_device_t *p_dev, uint16_t request, uint16_t value, uint8_t interface,
                                   uint16_t length, void *p_data)
{
	usb_setup_t setup;

	setup.request_type = request;    /* bRequest | bmRequestType (0x21) */
	setup.request_value = value;     /* wValue */
	setup.request_index = interface; /* wIndex: interface number */
	setup.request_length = length;   /* wLength */

	return R_USB_HostControlTransfer(&g_usbfs_hhid_basic_ctrl, &setup, (uint8_t *)p_data, p_dev->address);
}

static void hid_setup_next(hid_device_t *p_dev)
{
	while (p_dev->setup_step < (2U * p_dev->channel_count)) {
		hid_channel_t *p_channel = &p_dev->channels[p_dev->setup_step / 2U];
		bool idle_step = (0U != (p_dev->setup_step % 2U));

		if (p_channel->enabled && (!idle_step || (USB_HID_KEYBOARD == p_channel->type))) {
			fsp_err_t err = idle_step
			                    ? hid_class_request(p_dev, SET_IDLE, 0U, p_channel->interface, 0U, &p_dev->setup_data)
			                    : hid_class_request(p_dev, SET_PROTOCOL, BOOT_PROTOCOL, p_channel->interface, 0U,
			                                        &p_dev->setup_data);
			if (FSP_SUCCESS == err) {
				p_dev->ctrl_pending = idle_step ? CTRL_SET_IDLE : CTRL_SET_PROTOCOL;
				p_dev->ctrl_channel = (uint8_t)(p_dev->setup_step / 2U);
				return;
			}
			if (FSP_ERR_USB_BUSY == err) {
				p_dev->retry = true;
				return;
			}
			LOGE("%s submission failed: 0x%X", idle_step ? "SET_IDLE" : "SET_PROTOCOL", err);
			if (!idle_step) {
				p_channel->enabled = false;
			}
		}
		p_dev->setup_step++;
	}

	p_dev->setup_running = false;
	for (uint32_t i = 0; i < p_dev->channel_count; i++) {
		hid_channel_t *p_channel = &p_dev->channels[i];
		if (!p_channel->enabled) {
			continue;
		}

		if (USB_HID_KEYBOARD == p_channel->type) {
			p_dev->kbd_leds = KBD_LED_NUM_LOCK;
		}
		hid_read_start(p_dev, p_channel);
		if (p_channel->reading) {
			LOGD("USB %s ready (interface %" PRIu32 ")", (USB_HID_MOUSE == p_channel->type) ? "mouse" : "keyboard",
			     p_channel->interface);
		}
	}

	update_attach_bits();
	if (NULL != channel_find_by_type(p_dev, USB_HID_KEYBOARD)) {
		keyboard_leds_send(p_dev);
	}
}

static void keyboard_leds_send(hid_device_t *p_dev)
{
	hid_channel_t *p_keyboard = channel_find_by_type(p_dev, USB_HID_KEYBOARD);
	if (NULL == p_keyboard) {
		return;
	}
	if (p_dev->setup_running || (CTRL_NONE != p_dev->ctrl_pending)) {
		p_dev->led_dirty = true;
		return;
	}

	p_dev->led_data = p_dev->kbd_leds;
	p_dev->led_dirty = false;

	fsp_err_t err =
	    hid_class_request(p_dev, SET_REPORT, HID_OUTPUT_REPORT_ID0, p_keyboard->interface, 1U, &p_dev->led_data);
	if (FSP_SUCCESS == err) {
		p_dev->ctrl_pending = CTRL_SET_REPORT;
	} else if (FSP_ERR_USB_BUSY == err) {
		p_dev->led_dirty = true;
		p_dev->retry = true;
	} else {
		LOGW("Keyboard LED SET_REPORT submission failed: 0x%X", err);
	}
}

static fsp_err_t request_descriptor(hid_device_t *p_dev, uint8_t type, uint16_t length)
{
	usb_setup_t setup;

	setup.request_type = USB_GET_DESCRIPTOR | USB_DEV_TO_HOST | USB_STANDARD | USB_DEVICE;
	setup.request_value = (uint16_t)((uint16_t)type << 8);
	setup.request_index = 0;
	setup.request_length = length;

	return R_USB_HostControlTransfer(&g_usbfs_hhid_basic_ctrl, &setup, p_dev->descriptor, p_dev->address);
}

static uint8_t usb_hhid_default_in_pipe_get(uint8_t device_address)
{
	uint16_t ip = g_usbfs_hhid_basic_cfg.module_number;

	switch (device_address) {
	case 1:
	case 2: {
		return g_usb_hhid_int_in_pipe[ip];
	}

#if (USB_CFG_HHID_MULTI == USB_CFG_ENABLE)
	case 3: {
		return g_usb_hhid2_int_in_pipe[ip];
	}

	case 4: {
		return g_usb_hhid3_int_in_pipe[ip];
	}
#endif

	default: {
		return 0;
	}
	}
}

static fsp_err_t usb_hhid_extra_in_pipe_open(uint8_t device_address, const uint8_t *p_endpoint_desc, uint8_t *p_pipe)
{
	uint16_t ip = g_usbfs_hhid_basic_cfg.module_number;
	uint8_t pipe;

	/* Do not let the FSP USB task allocate a pipe (another device enumerating behind a hub) in between */
	vTaskSuspendAll();
	for (pipe = USB_INT_PIPE_START; pipe <= USB_INT_PIPE_END; pipe++) {
		if (USB_FALSE == g_usb_pipe_table[ip][pipe].use_flag) {
			break;
		}
	}
	if (pipe > USB_INT_PIPE_END) {
		(void)xTaskResumeAll();
		return FSP_ERR_USB_BUSY;
	}

	/* Same register values as usb_hstd_make_pipe_reg_info() for an interrupt IN endpoint */
	usb_pipe_table_reg_t reg = {0};
	reg.pipe_cfg = (uint16_t)(USB_TYPFIELD_INT | USB_DIR_H_IN | (p_endpoint_desc[2] & USB_EP_NUMMASK));
	reg.pipe_maxp = (uint16_t)((uint16_t)p_endpoint_desc[4] | ((uint16_t)p_endpoint_desc[5] << 8) |
	                           ((uint16_t)device_address << USB_DEVADDRBIT));
	reg.pipe_peri = usb_hstd_get_pipe_peri_value(g_usb_hstd_device_speed[ip], p_endpoint_desc[6]);
#if defined(USB_HIGH_SPEED_MODULE)
	if (USB_IP1 == ip) {
		reg.pipe_buf = usb_hstd_get_pipe_buf_value(pipe);
	}
#endif

	usb_hstd_set_pipe_info(ip, pipe, &reg);
	usb_utr_t utr = {0};
	utr.ip = (uint8_t)ip;
	utr.ipp = usb_hstd_get_usb_ip_adr(ip);
	usb_hstd_set_pipe_reg(&utr, pipe);
	(void)xTaskResumeAll();

	*p_pipe = pipe;

	return FSP_SUCCESS;
}

static fsp_err_t usb_hhid_extra_in_pipe_read(uint8_t pipe, uint8_t *p_buf, uint32_t size)
{
	uint16_t ip = g_usbfs_hhid_basic_cfg.module_number;
	usb_utr_t utr = {0}; /* Copied by usb_hstd_transfer_start_req() */

	utr.ip = (uint8_t)ip;
	utr.ipp = usb_hstd_get_usb_ip_adr(ip);
	utr.keyword = pipe;
	utr.p_tranadr = p_buf;
	utr.tranlen = size;
	utr.read_req_len = size;
	utr.complete = usb_hhid_read_complete;
	utr.segment = USB_TRAN_END;

	usb_er_t result = usb_hstd_transfer_start(&utr);
	if (result == USB_QOVR) {
		return FSP_ERR_USB_BUSY;
	}
	return result == USB_OK ? FSP_SUCCESS : FSP_ERR_USB_FAILED;
}

static void device_retry(hid_device_t *p_dev)
{
	p_dev->retry = false;
	for (uint8_t i = 0; i < p_dev->channel_count; i++) {
		hid_channel_t *channel = &p_dev->channels[i];
		if (channel->read_retry) {
			hid_read_start(p_dev, channel);
			update_attach_bits();
		}
	}
	if (CTRL_NONE != p_dev->ctrl_pending) {
		return;
	}
	if (DESCRIPTOR_NONE != p_dev->descriptor_state) {
		descriptor_submit(p_dev);
	} else if (p_dev->setup_running) {
		hid_setup_next(p_dev);
	} else if (p_dev->led_dirty) {
		keyboard_leds_send(p_dev);
	}
}

static void descriptor_submit(hid_device_t *p_dev)
{
	uint8_t type = (DESCRIPTOR_DEVICE == p_dev->descriptor_state) ? USB_DT_DEVICE : USB_DT_CONFIGURATION;
	fsp_err_t err = request_descriptor(p_dev, type, p_dev->descriptor_request_length);

	if (FSP_SUCCESS == err) {
		p_dev->ctrl_pending = CTRL_GET_DESCRIPTOR;
		return;
	}
	if (FSP_ERR_USB_BUSY == err) {
		p_dev->retry = true;
		return;
	}

	LOGE("Descriptor request failed: 0x%x", (unsigned int)err);
	p_dev->descriptor_state = DESCRIPTOR_NONE;
	hid_start(p_dev);
}

#if __USB_THREAD_DEBUG

static void debugOutputDeviceDescriptor(const char *tag, const uint8_t *data)
{
	uint8_t t8;
	uint16_t t16;

	LOG_D(tag, "Device Descriptor");
	for (t8 = 0; t8 < DEVICE_DESCRIPTOR_SIZE; t8++) {
		LOG_Printf("%02X ", data[t8]);
	}
	LOG_Printf("\r\n");

	LOG_PrintfEndl("bLength           : 0x%02X", data[0]);
	LOG_PrintfEndl("bDescriptorType   : 0x%02X", data[1]);

	t16 = data[3];
	t16 <<= 8;
	t16 |= data[2];
	LOG_PrintfEndl("bcdUSB            : 0x%04X", t16);
	LOG_PrintfEndl("bDeviceClass      : 0x%02X", data[4]);
	LOG_PrintfEndl("bDeviceSubClass   : 0x%02X", data[5]);
	LOG_PrintfEndl("bDeviceProtocol   : 0x%02X", data[6]);
	LOG_PrintfEndl("bMaxPacketSize0   : 0x%02X", data[7]);

	t16 = data[9];
	t16 <<= 8;
	t16 |= data[8];
	LOG_PrintfEndl("idVendor          : 0x%04X", t16);

	t16 = data[11];
	t16 <<= 8;
	t16 |= data[10];
	LOG_PrintfEndl("idProduct         : 0x%04X", t16);

	t16 = data[13];
	t16 <<= 8;
	t16 |= data[12];
	LOG_PrintfEndl("bcdDevice         : 0x%04X", t16);

	LOG_PrintfEndl("iManufacturer     : 0x%02X", data[14]);
	LOG_PrintfEndl("iProduct          : 0x%02X", data[15]);
	LOG_PrintfEndl("iSerialNumber     : 0x%02X", data[16]);
	LOG_PrintfEndl("bNumConfigurations: 0x%02X", data[17]);
}

static void debugOutputConfigurationDescriptor(const char *tag, const uint8_t *data)
{
	uint8_t t8;
	uint16_t total_length;

	LOG_D(tag, "Configuration Descriptor");
	for (t8 = 0; t8 < CONFIG_HEADER_SIZE; t8++) {
		LOG_Printf("%02X ", data[t8]);
	}
	LOG_Printf("\r\n");

	LOG_PrintfEndl("bLength            : 0x%02X", data[0]);
	LOG_PrintfEndl("bDescriptorType    : 0x%02X", data[1]);

	total_length = data[3];
	total_length <<= 8;
	total_length |= data[2];
	LOG_PrintfEndl("wTotalLength       : 0x%04X", total_length);

	LOG_PrintfEndl("bNumInterfaces     : 0x%02X", data[4]);
	LOG_PrintfEndl("bConfigurationValue: 0x%02X", data[5]);
	LOG_PrintfEndl("iConfiguration     : 0x%02X", data[6]);
	LOG_PrintfEndl("bmAttributes       : 0x%02X", data[7]);
	LOG_PrintfEndl("bMaxPower          : 0x%02X", data[8]);
}

static void debugDecodeInterfaceDescriptor(const uint8_t *data)
{
	LOG_PrintfEndl("bLength           : 0x%02X", data[0]);
	LOG_PrintfEndl("bDescriptorType   : 0x%02X", data[1]);
	LOG_PrintfEndl("bInterfaceNumber  : 0x%02X", data[2]);
	LOG_PrintfEndl("bAlternateSetting : 0x%02X", data[3]);
	LOG_PrintfEndl("bNumEndpoints     : 0x%02X", data[4]);

	LOG_Printf("bInterfaceClass   : 0x%02X", data[5]);
	if (data[5] == 0x03) {
		LOG_Printf(" [HID]");
	}
	LOG_Printf("\r\n");

	LOG_Printf("bInterfaceSubClass: 0x%02X", data[6]);
	if (data[6] == 0x01) {
		LOG_Printf(" [Boot]");
	}
	LOG_Printf("\r\n");

	LOG_Printf("bInterfaceProtocol: 0x%02X", data[7]);
	if (data[7] == 0x01) {
		LOG_Printf(" [Keyboard]");
	}
	else if (data[7] == 0x02) {
		LOG_Printf(" [Mouse]");
	}
	LOG_Printf("\r\n");

	LOG_PrintfEndl("iInterface        : 0x%02X", data[8]);
}

static void debugOutputInterfaceDescriptor(const char *tag, const uint8_t *data, uint32_t length)
{
	unsigned int interface_index = 0;
	unsigned int endpoint_index = 0;
	unsigned int hid_index = 0;

	LOG_D(tag, "Interface Descriptor:");
	LOG_PrintfEndl("Configuration Descriptor[0] All:");
	for (uint32_t i = 0; i < length; i++) {
		LOG_Printf("%02X ", data[i]);
	}
	LOG_Printf("\r\n");

	for (uint32_t offset = data[0]; offset < length;) {
		const uint8_t *desc = &data[offset];
		if (length - offset < 2 || desc[0] < 2 || desc[0] > length - offset) {
			LOG_W(tag, "Invalid descriptor length at offset %u", (unsigned int)offset);
			break;
		}
		switch (desc[1]) {
		case USB_DT_INTERFACE:
			LOG_PrintfEndl("Interface [%u]", interface_index++);
			if (desc[0] < 9) {
				LOG_W(tag, "Short interface descriptor");
				return;
			}
			debugDecodeInterfaceDescriptor(desc);
			endpoint_index = 0;
			hid_index = 0;
			break;
		case USB_DT_ENDPOINT:
			LOG_PrintfEndl("\tEndpoint [%u]", endpoint_index++);
			break;
		case 0x21: /* HID descriptor */
			LOG_PrintfEndl("\tHID [%u]", hid_index++);
			break;
		default:
			LOG_W(tag, "Unchecked bDescriptorType: 0x%02X", desc[1]);
			break;
		}
		offset += desc[0];
	}
}

#endif

static void descriptor_complete(hid_device_t *p_dev, uint32_t status, uint32_t data_size)
{
	descriptor_state_t completed = p_dev->descriptor_state;

	p_dev->descriptor_state = DESCRIPTOR_NONE;
	if ((USB_SETUP_STATUS_ACK != status) || (data_size > p_dev->descriptor_request_length)) {
		LOGE("Descriptor transfer failed: status=0x%lx length=%lu", (unsigned long)status, (unsigned long)data_size);
		hid_start(p_dev);
		return;
	}

	if (DESCRIPTOR_DEVICE == completed) {
	#if __USB_THREAD_DEBUG
		if (data_size >= DEVICE_DESCRIPTOR_SIZE && p_dev->descriptor[1] == USB_DT_DEVICE) {
			debugOutputDeviceDescriptor(__FUNCTION__, p_dev->descriptor);
		}
	#endif
		p_dev->descriptor_state = DESCRIPTOR_CONFIG_HEADER;
		p_dev->descriptor_request_length = CONFIG_HEADER_SIZE;
		descriptor_submit(p_dev);
		return;
	}

	if (DESCRIPTOR_CONFIG_HEADER == completed) {
		const uint8_t *p = p_dev->descriptor;
		p_dev->config_length = (uint16_t)((uint16_t)p[2] | ((uint16_t)p[3] << 8));
		if ((data_size < CONFIG_HEADER_SIZE) || (p[0] < CONFIG_HEADER_SIZE) || (USB_DT_CONFIGURATION != p[1]) ||
		    (p_dev->config_length < CONFIG_HEADER_SIZE)) {
			LOGE("Invalid configuration descriptor header");
			hid_start(p_dev);
			return;
		}
	#if __USB_THREAD_DEBUG
		debugOutputConfigurationDescriptor(__FUNCTION__, p);
	#endif
		p_dev->descriptor_state = DESCRIPTOR_CONFIG_BODY;
		p_dev->descriptor_request_length =
		    (p_dev->config_length < DESCRIPTOR_BUFFER_SIZE) ? p_dev->config_length : DESCRIPTOR_BUFFER_SIZE;
		descriptor_submit(p_dev);
		return;
	}

	if (data_size < p_dev->config_length) {
		LOGW("Configuration descriptor truncated to %u bytes", (unsigned)data_size);
	}
	if (data_size >= CONFIG_HEADER_SIZE && p_dev->descriptor[1] == USB_DT_CONFIGURATION &&
	    p_dev->descriptor[0] >= CONFIG_HEADER_SIZE) {
	#if __USB_THREAD_DEBUG
		debugOutputInterfaceDescriptor(__FUNCTION__, p_dev->descriptor, data_size);
	#endif
		channels_from_config(p_dev, data_size);
	}
	hid_start(p_dev);
}

static void channels_from_config(hid_device_t *p_dev, uint32_t length)
{
	const uint8_t *p_desc = p_dev->descriptor;
	uint32_t offset = 0;
	uint8_t default_pipe = usb_hhid_default_in_pipe_get(p_dev->address);
	const usb_pipe_table_t *fsp_pipe = &g_usb_pipe_table[g_usbfs_hhid_basic_cfg.module_number][default_pipe];
	bool candidate = false;
	uint8_t if_number = 0;
	uint8_t if_protocol = 0;

	while (((offset + 2U) <= length) && (p_desc[offset] >= 2U) && ((offset + p_desc[offset]) <= length)) {
		const uint8_t *p = &p_desc[offset];

		if (USB_DT_INTERFACE == p[1]) {
			if (p[0] < 9U) {
				break;
			}
			if_number = p[2];
			if_protocol = p[7];
			candidate = (0U == p[3]) && (USB_IFCLS_HID == p[5]) && (1U == p[6]) &&
			            ((USB_HID_KEYBOARD == if_protocol) || (USB_HID_MOUSE == if_protocol)) &&
			            (NULL == channel_find_by_type(p_dev, if_protocol)) && (p_dev->channel_count < MAX_HID_CHANNELS);
		} else if (candidate && (USB_DT_ENDPOINT == p[1]) && (p[0] >= ENDPOINT_DESCRIPTOR_SIZE) &&
		           (0U != (p[2] & USB_EP_DIR_IN)) && (USB_EP_INT == (p[3] & 3U))) {
			hid_channel_t *p_channel = &p_dev->channels[p_dev->channel_count++];
			p_channel->type = if_protocol;
			p_channel->interface = if_number;
			p_channel->extra_pipe = !default_pipe || ((p[2] & USB_EP_NUMMASK) != (fsp_pipe->pipe_cfg & USB_EP_NUMMASK));
			p_channel->enabled = true;
			p_channel->max_packet = (uint16_t)(((uint32_t)p[4] | ((uint32_t)p[5] << 8)) & 0x07FFU);
			memcpy(p_channel->endpoint, p, ENDPOINT_DESCRIPTOR_SIZE);
			candidate = false;
		}
		offset += p_desc[offset];
	}
}

static void hid_start(hid_device_t *p_dev)
{
	if (0U == p_dev->channel_count && p_dev->fallback_boot) {
		channels_from_fsp(p_dev);
	}

	for (uint32_t i = 0; i < p_dev->channel_count; i++) {
		hid_channel_t *p_channel = &p_dev->channels[i];
		fsp_err_t err = FSP_SUCCESS;

		p_channel->read_size = p_channel->max_packet;
		if (p_channel->read_size > HID_READ_BUFFER_SIZE ||
		    p_channel->read_size < ((USB_HID_MOUSE == p_channel->type) ? MOUSE_REPORT_SIZE : KEYBOARD_REPORT_SIZE)) {
			LOGE("Interface %u max packet size %u is unsupported for a boot report", (unsigned int)p_channel->interface,
			     (unsigned int)p_channel->max_packet);
			p_channel->enabled = false;
			continue;
		}

		if (p_channel->extra_pipe) {
			err = usb_hhid_extra_in_pipe_open(p_dev->address, p_channel->endpoint, &p_channel->pipe);
		} else {
			p_channel->pipe = usb_hhid_default_in_pipe_get(p_dev->address);
			err = (0U != p_channel->pipe) ? FSP_SUCCESS : FSP_ERR_USB_FAILED;
		}
		if (FSP_SUCCESS != err) {
			LOGW("No free interrupt pipe for interface %u (%s ignored): 0x%x", (unsigned int)p_channel->interface,
			     (USB_HID_MOUSE == p_channel->type) ? "mouse" : "keyboard", (unsigned int)err);
			p_channel->enabled = false;
			continue;
		}

		LOGI("USB %s selected (interface=%u, endpoint=0x%02X, max packet=%u, pipe=%u%s)",
		     (USB_HID_MOUSE == p_channel->type) ? "mouse" : "keyboard", (unsigned int)p_channel->interface,
		     (unsigned int)p_channel->endpoint[2], (unsigned int)p_channel->max_packet, (unsigned int)p_channel->pipe,
		     p_channel->extra_pipe ? ", additional pipe" : "");
	}

	p_dev->setup_running = true;
	p_dev->setup_step = 0;
	hid_setup_next(p_dev);
}

static hid_channel_t *channel_find_by_pipe(hid_device_t *p_dev, uint8_t pipe)
{
	for (uint32_t i = 0; i < p_dev->channel_count; i++) {
		if (p_dev->channels[i].reading && (0U != pipe) && (p_dev->channels[i].pipe == pipe)) {
			return &p_dev->channels[i];
		}
	}
	return NULL;
}

static bool keyboard_locks_update(hid_device_t *p_dev, const uint8_t *p_report)
{
	static const uint8_t lock_keys[] = {KEY_NUM_LOCK, KEY_CAPS_LOCK, KEY_SCROLL_LOCK};
	static const uint8_t lock_leds[] = {KBD_LED_NUM_LOCK, KBD_LED_CAPS_LOCK, KBD_LED_SCROLL_LOCK};
	uint8_t old_leds = p_dev->kbd_leds;

	if (hid_keyboard_is_phantom(p_report)) {
		return false;
	}
	for (uint32_t i = 0; i < sizeof(lock_keys); i++) {
		if (hid_keyboard_has_key(p_report, lock_keys[i]) && !hid_keyboard_has_key(p_dev->kbd_prev, lock_keys[i])) {
			p_dev->kbd_leds ^= lock_leds[i];
		}
	}
	memcpy(p_dev->kbd_prev, p_report, sizeof(p_dev->kbd_prev));

	return old_leds != p_dev->kbd_leds;
}

static bool hid_keyboard_is_phantom(const uint8_t *p_report)
{
	bool error = false;
	for (uint32_t i = KEY_FIRST_SLOT; i < KEYBOARD_REPORT_SIZE; i++) {
		if (p_report[i] > KEY_ERROR_LAST) {
			return false;
		}
		if (0U != p_report[i]) {
			error = true;
		}
	}
	return error;
}

static bool hid_keyboard_has_key(const uint8_t *p_report, uint8_t code)
{
	for (uint32_t i = KEY_FIRST_SLOT; i < KEYBOARD_REPORT_SIZE; i++) {
		if (p_report[i] == code) {
			return true;
		}
	}
	return false;
}

static void hid_read_start(hid_device_t *p_dev, hid_channel_t *p_channel)
{
	uint8_t *p_buf = p_dev->read_buf[p_channel - p_dev->channels];
	fsp_err_t err;

	if (p_channel->extra_pipe) {
		err = usb_hhid_extra_in_pipe_read(p_channel->pipe, p_buf, p_channel->read_size);
	} else {
		err = R_USB_Read(&g_usbfs_hhid_basic_ctrl, p_buf, p_channel->read_size, p_dev->address);
	}
	p_channel->reading = (err == FSP_SUCCESS);
	p_channel->read_retry = (err == FSP_ERR_USB_BUSY);
	if (p_channel->read_retry) {
		p_dev->retry = true;
	} else if (!p_channel->reading) {
		LOGE("Read submission failed on pipe %u: 0x%X", p_channel->pipe, err);
	}
}

static void update_attach_bits(void)
{
	EventBits_t attached = 0;
	for (unsigned i = 1; i <= HHID_MAX_DEVICE_ADDRESS; ++i) {
		const hid_device_t *device = &s_devices[i];
		for (unsigned j = 0; j < device->channel_count; ++j) {
			const hid_channel_t *channel = &device->channels[j];
			if (channel->reading || channel->read_retry) {
				attached |=
				    channel->type == USB_HID_MOUSE ? USB_THREAD_MSG_MOUSE_ATTACH : USB_THREAD_MSG_KEYBOARD_ATTACH;
			}
		}
	}

	EventBits_t previous = xEventGroupGetBits(g_usb_thread_event);
	EventBits_t changed = previous ^ attached;
	EventBits_t set = 0, clear = 0;
	if (changed & USB_THREAD_MSG_MOUSE_ATTACH) {
		bool present = (attached & USB_THREAD_MSG_MOUSE_ATTACH) != 0;
		set |= present ? USB_THREAD_MSG_MOUSE_ATTACH : USB_THREAD_MSG_MOUSE_DEATTACH;
		clear |= present ? USB_THREAD_MSG_MOUSE_DEATTACH : USB_THREAD_MSG_MOUSE_ATTACH;
	}
	if (changed & USB_THREAD_MSG_KEYBOARD_ATTACH) {
		bool present = (attached & USB_THREAD_MSG_KEYBOARD_ATTACH) != 0;
		set |= present ? USB_THREAD_MSG_KEYBOARD_ATTACH : USB_THREAD_MSG_KEYBOARD_DEATTACH;
		clear |= present ? USB_THREAD_MSG_KEYBOARD_DEATTACH : USB_THREAD_MSG_KEYBOARD_ATTACH;
	}
	if (clear) {
		xEventGroupClearBits(g_usb_thread_event, clear);
		xEventGroupSetBits(g_usb_thread_event, set);
	}
}

static void hid_read_complete(hid_device_t *p_dev, const hhid_event_t *event)
{
	hid_channel_t *channel = channel_find_by_pipe(p_dev, event->pipe);
	if (!channel) {
		return;
	}
	if (event->status != FSP_SUCCESS && event->status != FSP_ERR_USB_SIZE_SHORT) {
		LOGW("Read failed on pipe %u: 0x%X", event->pipe, (unsigned)event->status);
		channel->reading = false;
		update_attach_bits();
		return;
	}

	bool keyboard = channel->type == USB_HID_KEYBOARD;
	uint32_t minimum = keyboard ? KEYBOARD_REPORT_SIZE : MOUSE_REPORT_SIZE;
	if (event->data_size >= minimum && event->data_size <= channel->read_size) {
		USB_HID_QueueContentType report = {0};
		report.device_type = keyboard ? USB_HID_TYPE_KEYBOARD : USB_HID_TYPE_MOUSE;
		memcpy(report.data, p_dev->read_buf[channel - p_dev->channels], event->data_size);
		if (keyboard) {
			if (keyboard_locks_update(p_dev, report.data)) {
				keyboard_leds_send(p_dev);
			}
			report.flag = p_dev->kbd_leds & (KBD_LED_NUM_LOCK | KBD_LED_CAPS_LOCK);
		}
		/* A keyboard-only connection may have no queue consumer. Keep servicing both pipes. */
		if (xQueueSend(g_usb_data_queue, &report, 0) != pdPASS) {
			LOGW("g_usb_data_queue full");
		}
	} else {
		LOGW("Invalid HID report size %u on pipe %u", (unsigned)event->data_size, event->pipe);
	}
	hid_read_start(p_dev, channel);
	if (!channel->reading) {
		update_attach_bits();
	}
}

static void hid_request_complete(hid_device_t *p_dev, const hhid_event_t *event)
{
	uint16_t request = event->request_type & USB_BREQUEST;
	ctrl_request_t pending = p_dev->ctrl_pending;
	if (pending == CTRL_GET_DESCRIPTOR && request == USB_GET_DESCRIPTOR) {
		p_dev->ctrl_pending = CTRL_NONE;
		descriptor_complete(p_dev, event->status, event->data_size);
	} else if ((pending == CTRL_SET_PROTOCOL && request == USB_HID_SET_PROTOCOL) ||
	           (pending == CTRL_SET_IDLE && request == USB_HID_SET_IDLE)) {
		hid_channel_t *channel = &p_dev->channels[p_dev->ctrl_channel];
		if (event->status != USB_SETUP_STATUS_ACK) {
			LOGW("%s rejected on interface %u", pending == CTRL_SET_PROTOCOL ? "SET_PROTOCOL" : "SET_IDLE",
			     channel->interface);
			if (pending == CTRL_SET_PROTOCOL) {
				channel->enabled = false;
			}
		}
		p_dev->ctrl_pending = CTRL_NONE;
		p_dev->setup_step++;
		hid_setup_next(p_dev);
	} else if (pending == CTRL_SET_REPORT && request == USB_HID_SET_REPORT) {
		p_dev->ctrl_pending = CTRL_NONE;
		if (event->status != USB_SETUP_STATUS_ACK) {
			LOGW("Keyboard LED SET_REPORT rejected");
		}
		if (p_dev->led_dirty) {
			keyboard_leds_send(p_dev);
		}
	}
}

static void usb_handle_event(const hhid_event_t *event)
{
	hid_device_t *p_dev = device_get(event->device_address);
	if (event->event == USB_STATUS_NOT_SUPPORT) {
		LOGW("USB device not supported");
		return;
	}
	if (!p_dev) {
		return;
	}
	if (event->event == USB_STATUS_CONFIGURED) {
		if (p_dev->in_use) {
			return;
		}
		p_dev->in_use = true;
		p_dev->address = event->device_address;
		p_dev->fallback_boot = event->fallback_boot;
		p_dev->fallback_interface = event->fallback_interface;
		p_dev->descriptor_state = DESCRIPTOR_DEVICE;
		p_dev->descriptor_request_length = DEVICE_DESCRIPTOR_SIZE;
		LOGI("USB configured (address=%u)", p_dev->address);
		descriptor_submit(p_dev);
	} else if (p_dev->in_use) {
		switch (event->event) {
		case USB_STATUS_READ_COMPLETE:
			hid_read_complete(p_dev, event);
			break;
		case USB_STATUS_REQUEST_COMPLETE:
			hid_request_complete(p_dev, event);
			break;
		case USB_STATUS_DETACH:
			LOGI("USB detached (address=%u)", p_dev->address);
			memset(p_dev, 0, sizeof(*p_dev));
			update_attach_bits();
			break;
		default:
			break;
		}
	}
}
