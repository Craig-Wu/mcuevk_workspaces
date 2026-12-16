#include <stdio.h>

#include "console.h"
#include "main_thread.h"
#include "usb_hid_code.h"
#include "usb_thread.h"
#include "utils/log.h"

static I2C_DeviceType s_i2c0;
static USB_THREAD_ParamType s_usb_thread_param = { .i2c_device = &s_i2c0 };

static void displayKeyboardData(const USB_HID_QueueContentType *report);
static void displayMouseData(const uint8_t *data);
static void ledThread(void *param);

void main_thread_entry(void *pvParameters)
{
	I2C_ConfigType i2c_cfg = { .inst = &g_i2c_master0, .model = I2C_MODEL_IIC_MASTER };
	USB_HID_QueueContentType report;
	EventBits_t previous = 0;

	FSP_PARAMETER_NOT_USED(pvParameters);
	CONSOLE_Init();
	printf("\x1b[2J\x1b[H\x1b[0mFSP Version: %s\r\n", FSP_VERSION_STRING);

	if (xTaskCreate(ledThread, "ledThread", 0x100, NULL, 2, NULL) != pdPASS) {
		printf("LED thread creation failed\r\n");
	}

	if (I2C_Init(&s_i2c0, &i2c_cfg) != FSP_SUCCESS) {
		printf("I2C initialization failed\r\n");
		goto exit;
	}
	s_usb_thread_param.i2c_sem = xSemaphoreCreateMutex();
	if (s_usb_thread_param.i2c_sem == NULL) {
		printf("USB I2C mutex creation failed\r\n");
		goto exit;
	}
	/* USB_Thread runs above main (priority 2) and creates its queues before it first blocks. */
	if (xTaskCreate(USB_Thread, "USB_Thread", 0x400, &s_usb_thread_param, 3, &g_usb_thread_handle) != pdPASS) {
		vSemaphoreDelete(s_usb_thread_param.i2c_sem);
		printf("USB thread creation failed\r\n");
		goto exit;
	}
	if (g_usb_data_queue == NULL || g_usb_thread_event == NULL) {
		printf("USB thread initialization failed\r\n");
		goto exit;
	}

	while (1) {
		EventBits_t events = xEventGroupGetBits(g_usb_thread_event);
		EventBits_t newly_set = events & ~previous;
		previous = events;
		if (events & USB_THREAD_MSG_ERROR_EXIT) {
			printf("USB thread stopped due to an error\r\n");
			break;
		}
		if (newly_set & USB_THREAD_MSG_KEYBOARD_ATTACH) {
			printf("Keyboard connected\r\n");
		}
		if (newly_set & USB_THREAD_MSG_KEYBOARD_DEATTACH) {
			printf("Keyboard disconnected\r\n");
		}
		if (newly_set & USB_THREAD_MSG_MOUSE_ATTACH) {
			printf("Mouse connected\r\n");
		}
		if (newly_set & USB_THREAD_MSG_MOUSE_DEATTACH) {
			printf("Mouse disconnected\r\n");
		}

		if (xQueueReceive(g_usb_data_queue, &report, pdMS_TO_TICKS(50)) == pdPASS) {
			switch (report.device_type) {
			case USB_HID_TYPE_KEYBOARD:
				displayKeyboardData(&report);
				break;
			case USB_HID_TYPE_MOUSE:
				displayMouseData(report.data);
				break;
			default:
				break;
			}
		}
	}

exit:
	vTaskDelete(NULL);
}

static void ledThread(void *param)
{
	TickType_t last_wake = xTaskGetTickCount();
	const TickType_t half_period = pdMS_TO_TICKS(500);

	FSP_PARAMETER_NOT_USED(param);
	while (1) {
		R_IOPORT_PinWrite(g_ioport.p_ctrl, USER_LED, BSP_IO_LEVEL_HIGH);
		xTaskDelayUntil(&last_wake, half_period);
		R_IOPORT_PinWrite(g_ioport.p_ctrl, USER_LED, BSP_IO_LEVEL_LOW);
		xTaskDelayUntil(&last_wake, half_period);
	}
}

static void displayKeyboardData(const USB_HID_QueueContentType *report)
{
	static const char * const modifiers[] = {
		"Left Ctrl", "Left Shift", "Left Alt", "Left Windows",
		"Right Ctrl", "Right Shift", "Right Alt", "Right Windows"
	};
	const uint8_t *data = report->data;
	bool shift = (data[0] & (HID_BP_BIT_LEFT_SHIFT | HID_BP_BIT_RIGHT_SHIFT)) != 0;
	bool caps_lock = (report->flag & 0x02U) != 0;
	bool num_lock = (report->flag & 0x01U) != 0;
	bool printed = false;

	for (unsigned i = 0; i < sizeof(modifiers) / sizeof(modifiers[0]); i++) {
		if (data[0] & (1U << i)) {
			printf("%s%s", printed ? " + " : "Keys: ", modifiers[i]);
			printed = true;
		}
	}
	for (unsigned i = 2; i < 8; i++) {
		uint8_t code = data[i];
		if (code < HID_BP_KEYBOARD_A) {
			continue; /* Empty slot or keyboard error indication. */
		}
		const char *name = "Unknown key";
		if (code < HID_BP_CODE_STRING_LEN) {
			bool alternate = shift;
			if (HID_CodeIsKeypad(code)) {
				alternate = !num_lock; /* Row 0 contains the keypad digits. */
			} else if (code <= HID_BP_KEYBOARD_Z) {
				alternate = shift != caps_lock;
			}
			name = g_usb_hid_bp_decode_string[alternate][code];
		}
		printf("%s%s", printed ? " + " : "Keys: ", name);
		printed = true;
	}
	if (printed) {
		printf("\r\n");
	}
}

static void displayMouseData(const uint8_t *data)
{
	static const char * const buttons[] = { "Left", "Right", "Middle" };
	bool printed = false;

	printf("Mouse X: %d, Y: %d, buttons: ", (int8_t)data[1], (int8_t)data[2]);
	for (unsigned i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++) {
		if (data[0] & (1U << i)) {
			printf("%s%s", printed ? " + " : "", buttons[i]);
			printed = true;
		}
	}
	printf("%s\r\n", printed ? "" : "none");
}

#if LOG_CFG_EN_TIMESTAMP
void LOG_GetTime(uint32_t *s, uint32_t *ms)
{
	TickType_t tick;

	if (__get_IPSR() == 0) {
		tick = xTaskGetTickCount();
	}
	else {
		tick = xTaskGetTickCountFromISR();
	}

	*s = tick / 1000;
	*ms = tick % 1000;
}
#endif
