# BBQ20KBD QMK port
#
# The BB Q20 (BlackBerry Classic) keyboard module with its PAT9125EL optical
# trackpad, on the Solder Party bbq20kbd breakout (RP2040).
#
# The Q20's membrane matrix has no diodes: columns are driven low one at a
# time and rows are read (ROW2COL). The custom matrix also folds the
# standalone "end" button (GP10, not part of the membrane) into the unused
# matrix cell [6,0].
CUSTOM_MATRIX = lite
# CUSTOM_MATRIX=lite only pulls in quantum/matrix_common.c; the actual
# scan implementation has to be added explicitly or the weak no-op stubs
# are linked instead (which silently yields a keyboard with no keys).
SRC += matrix.c
SRC += trackpad_scroll.c
SRC += backlight_timeout.c

# PAT9125EL optical trackpad, hung off I2C1 (GP18/GP23) and implemented in
# bbq20kbd.c as a custom pointing device driver.
POINTING_DEVICE_DRIVER = custom

# Pulls in drivers/i2c_master.c and enables HAL_USE_I2C for ChibiOS.
I2C_DRIVER_REQUIRED = yes

# This is a permanently USB-powered keyboard with no remote-wakeup need.
# QMK's USB suspend/wakeup path scans the matrix and records pressed keys in
# wakeup_matrix; on this host that scan poisons the wakeup bookkeeping and
# keypress_is_wakeup_key() suppresses action_exec() for every key. Disabling
# the startup check is the supported fix for keyboards that do not use USB
# suspend/wakeup. Without it, keys and the matrix click stop working even
# though the debounced matrix and HID transport are healthy.
NO_USB_STARTUP_CHECK = yes
