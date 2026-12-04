#pragma once

#define VERSION_MAJOR		1
#define VERSION_MINOR		2

#define KEY_FIFO_SIZE		31       // number of keys in the public FIFO

// USB trackpad pointer acceleration (three-band gain, see REG_ID_TP1/TP2/TPG)
// The gain is expressed in 1/16 units, 16 = 1x (no acceleration).
#define TPACCEL_T1_DEFAULT		2    // counts/ms below which the gain stays 1x
#define TPACCEL_T2_DEFAULT		8    // counts/ms above which the max gain applies
#define TPACCEL_GAIN_MAX_DEFAULT	40   // max gain (40 = 2.5x), mid band gets the average of 1x and this
