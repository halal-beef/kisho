#pragma once

#define ACPM_MAILBOX_BASE       0x02040000
#define ACPM_IPC_CHANNELS       (ACPM_MAILBOX_BASE + 0x0008)

#define ACPM_CHANNEL_ID         1
#define ACPM_QUEUE_LENGTH       3
#define ACPM_QUEUE_ELEMENT_SIZE 16

#define ACPM_AP_RX_QUEUE        0x02040a08
#define ACPM_AP_TX_QUEUE        0x02040a48

#define ACPM_INTGR0             0x15900008
#define ACPM_INTCR1             0x15900020
#define ACPM_INTSR1             0x15900028
#define ACPM_AP_ISSR0           0x15900080
#define ACPM_AP_ISSR1           0x15900084
#define ACPM_AP_ISSR2           0x15900088
#define ACPM_AP_ISSR3           0x1590008c

#define ACPM_READY_MAGIC        0x1234abcd
