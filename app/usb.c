#include "usb.h"

#include "backlight.h"
#include "keyboard.h"
#include "touchpad.h"
#include "reg.h"

#include <hardware/irq.h>
#include <pico/mutex.h>
#include <pico/time.h>
#include <tusb.h>

#define USB_LOW_PRIORITY_IRQ	31
#define USB_TASK_INTERVAL_US	1000

// pointer acceleration, see apply_acceleration()
#define USB_ACCEL_MIN_DT_US		100       // smallest dt used for the speed estimate
#define USB_ACCEL_PAUSE_US		100 * 1000 // gaps larger than this count as a new gesture
#define USB_ACCEL_GAIN_OFF		16        // gain is in 1/16 units, this value means 1x

static struct
{
	mutex_t mutex;
	bool mouse_moved;
	uint8_t mouse_btn;
	uint64_t last_touch_us;

	uint8_t write_buffer[2];
	uint8_t write_len;
} self;

// TODO: What about Ctrl?
// TODO: What should L1, L2, R1, R2 do
// TODO: Should touch send arrow keys as an option?

static void low_priority_worker_irq(void)
{
	if (mutex_try_enter(&self.mutex, NULL)) {
		tud_task();

		mutex_exit(&self.mutex);
	}
}

static int64_t timer_task(alarm_id_t id, void *user_data)
{
	(void)id;
	(void)user_data;

	irq_set_pending(USB_LOW_PRIORITY_IRQ);

	return USB_TASK_INTERVAL_US;
}

static void key_cb(char key, enum key_state state)
{
	// Don't send mods over USB
	if ((key == KEY_MOD_SHL) ||
		(key == KEY_MOD_SHR) ||
		(key == KEY_MOD_ALT) ||
		(key == KEY_MOD_SYM) || 
		(key == KEY_MOD_CTL)) 
		return;

	if (tud_hid_n_ready(USB_ITF_KEYBOARD) && reg_is_bit_set(REG_ID_CF2, CF2_USB_KEYB_ON)) {
		uint8_t conv_table[128][2]		= { HID_ASCII_TO_KEYCODE };
		conv_table['\n'][1]				= HID_KEY_ENTER; // Fixup: Enter instead of Return
		conv_table[KEY_JOY_UP][1]		= HID_KEY_ARROW_UP;
		conv_table[KEY_JOY_DOWN][1]		= HID_KEY_ARROW_DOWN;
		conv_table[KEY_JOY_LEFT][1]		= HID_KEY_ARROW_LEFT;
		conv_table[KEY_JOY_RIGHT][1]	= HID_KEY_ARROW_RIGHT;
		conv_table[KEY_HOME][1]         = HID_KEY_HOME;
		conv_table[KEY_END][1]          = HID_KEY_END;
		conv_table[KEY_PAGE_UP][1]      = HID_KEY_PAGE_UP;
		conv_table[KEY_PAGE_DOWN][1]    = HID_KEY_PAGE_DOWN;
		conv_table[KEY_BTN_LEFT2][1]    = HID_KEY_GUI_LEFT;
		conv_table[KEY_BTN_RIGHT1][1]   = HID_KEY_ESCAPE;

		conv_table[KEY_DELETE][0]		= 0; // DISABLE SHIFT MOD
		conv_table[KEY_DELETE][1]		= HID_KEY_DELETE;

		uint8_t keycode[6] = { 0 };
		uint8_t modifier   = 0;

		if (state == KEY_STATE_PRESSED) {
			if (conv_table[(int)key][0])
				modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
			
			if(keyboard_is_mod_on(KEY_MOD_ID_CTL)) {
				modifier = KEYBOARD_MODIFIER_LEFTCTRL;
			}

			keycode[0] = conv_table[(int)key][1];
		}

		if (state != KEY_STATE_HOLD)
			tud_hid_n_keyboard_report(USB_ITF_KEYBOARD, 0, modifier, keycode);
	}

	if (tud_hid_n_ready(USB_ITF_MOUSE) && reg_is_bit_set(REG_ID_CF2, CF2_USB_MOUSE_ON)) {
		if (key == KEY_JOY_CENTER) {
			if (state == KEY_STATE_PRESSED) {
				self.mouse_btn = MOUSE_BUTTON_LEFT;
				self.mouse_moved = false;
				tud_hid_n_mouse_report(USB_ITF_MOUSE, 0, MOUSE_BUTTON_LEFT, 0, 0, 0, 0);
			} else if ((state == KEY_STATE_HOLD) && !self.mouse_moved) {
				self.mouse_btn = MOUSE_BUTTON_RIGHT;
				tud_hid_n_mouse_report(USB_ITF_MOUSE, 0, MOUSE_BUTTON_RIGHT, 0, 0, 0, 0);
			} else if (state == KEY_STATE_RELEASED) {
				self.mouse_btn = 0x00;
				tud_hid_n_mouse_report(USB_ITF_MOUSE, 0, 0x00, 0, 0, 0, 0);
			}
		}
	}
}
static struct key_callback key_callback = { .func = key_cb };

// Scales the trackpad deltas sent over the USB HID mouse interface based on
// how fast the pointer is moving: gain 1x below REG_ID_TP1, the average of 1x
// and the REG_ID_TPG gain between REG_ID_TP1 and REG_ID_TP2, and the full
// REG_ID_TPG gain at or above REG_ID_TP2. The gain is expressed in 1/16 units.
// Runs in the touchpad motion IRQ context, so the math is integer-only.
// The I2C puppet path (REG_TOX/REG_TOY) is not affected by this.
static void apply_acceleration(int8_t x, int8_t y, int8_t *out_x, int8_t *out_y)
{
	const uint64_t now_us = to_us_since_boot(get_absolute_time());
	const uint64_t dt_us = now_us - self.last_touch_us;
	self.last_touch_us = now_us;

	// gain of 16 (or less) means 1x, ie. acceleration disabled
	const int gain_max = reg_get_value(REG_ID_TPG);
	if (gain_max <= USB_ACCEL_GAIN_OFF) {
		*out_x = x;
		*out_y = y;
		return;
	}

	const int t1 = reg_get_value(REG_ID_TP1);
	const int t2 = reg_get_value(REG_ID_TP2);

	// estimate the pointer speed in trackpad counts per ms
	int speed = 0;

	if (dt_us < USB_ACCEL_PAUSE_US) {
		uint32_t dt = (dt_us < USB_ACCEL_MIN_DT_US) ? USB_ACCEL_MIN_DT_US : (uint32_t)dt_us;

		const int ax = (x < 0) ? -(int)x : (int)x;
		const int ay = (y < 0) ? -(int)y : (int)y;
		const int mag = (ax > ay) ? ax : ay;

		speed = (mag * 1000) / (int)dt;
	}
	// else: the pointer was stationary or lifted, start a new gesture at speed 0

	int gain = USB_ACCEL_GAIN_OFF; // 1x below t1
	if (speed >= t2) {
		gain = gain_max;
	} else if (speed >= t1) {
		gain = (USB_ACCEL_GAIN_OFF + gain_max) / 2;
	}

	// scale and clamp to the [-127, 127] range of the HID report
	const int sx = ((int)x * gain) / USB_ACCEL_GAIN_OFF;
	const int sy = ((int)y * gain) / USB_ACCEL_GAIN_OFF;

	*out_x = (int8_t)((sx > 127) ? 127 : ((sx < -127) ? -127 : sx));
	*out_y = (int8_t)((sy > 127) ? 127 : ((sy < -127) ? -127 : sy));
}

static void touch_cb(int8_t x, int8_t y)
{
	if (!tud_hid_n_ready(USB_ITF_MOUSE) || !reg_is_bit_set(REG_ID_CF2, CF2_USB_MOUSE_ON))
		return;

	self.mouse_moved = true;

	int8_t accel_x = x;
	int8_t accel_y = y;

	apply_acceleration(x, y, &accel_x, &accel_y);

	tud_hid_n_mouse_report(USB_ITF_MOUSE, 0, self.mouse_btn, accel_x, accel_y, 0, 0);
}
static struct touch_callback touch_callback = { .func = touch_cb };

uint16_t tud_hid_get_report_cb(uint8_t itf, uint8_t report_id, hid_report_type_t report_type, uint8_t *buffer, uint16_t reqlen)
{
	// TODO not Implemented
	(void)itf;
	(void)report_id;
	(void)report_type;
	(void)buffer;
	(void)reqlen;

	return 0;
}

void tud_hid_set_report_cb(uint8_t itf, uint8_t report_id, hid_report_type_t report_type, uint8_t const *buffer, uint16_t len)
{
	// TODO set LED based on CAPLOCK, NUMLOCK etc...
	(void)itf;
	(void)report_id;
	(void)report_type;
	(void)buffer;
	(void)len;
}

void tud_vendor_rx_cb(uint8_t itf)
{
//	printf("%s: itf: %d, avail: %d\r\n", __func__, itf, tud_vendor_n_available(itf));

	uint8_t buff[64] = { 0 };
	tud_vendor_n_read(itf, buff, 64);
//	printf("%s: %02X %02X %02X\r\n", __func__, buff[0], buff[1], buff[2]);

	reg_process_packet(buff[0], buff[1], self.write_buffer, &self.write_len);

	tud_vendor_n_write(itf, self.write_buffer, self.write_len);
}

void tud_mount_cb(void)
{
	// Send mods over USB by default if USB connected
	reg_set_value(REG_ID_CFG, reg_get_value(REG_ID_CFG) | CFG_REPORT_MODS);
}

mutex_t *usb_get_mutex(void)
{
	return &self.mutex;
}

void usb_init(void)
{
	tusb_init();

	keyboard_add_key_callback(&key_callback);

	touchpad_add_touch_callback(&touch_callback);

	// create a new interrupt that calls tud_task, and trigger that interrupt from a timer
	irq_set_exclusive_handler(USB_LOW_PRIORITY_IRQ, low_priority_worker_irq);
	irq_set_enabled(USB_LOW_PRIORITY_IRQ, true);

	mutex_init(&self.mutex);
	add_alarm_in_us(USB_TASK_INTERVAL_US, timer_task, NULL, true);
}
