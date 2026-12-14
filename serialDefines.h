#ifndef SERIALDEFINES_H
#define SERIALDEFINES_H

#include <stdint.h>

/* ============================================================================
 *  GUI -> BOARD : command IDs
 *  Keep in sync with UartCommands_e in firmware app.h.
 *  New commands are appended at the end so existing IDs don't shift.
 * ==========================================================================*/
typedef enum: uint8_t{

    CMD_DC_MOTOR_SET_SPEED,
    CMD_DC_MOTOR_ROTATE_CW,
    CMD_DC_MOTOR_ROTATE_CCW,
    CMD_DC_MOTOR_STOP,
    CMD_SERVO_SET_PARAMS,
    CMD_SERVO_GO_TO_POSITION,
    CMD_LED_SET_COLOR_SINGLE,
    CMD_LED_SET_COLOR_ALL,
    CMD_LED_SET_INDEX,
    CMD_SOLENOID_ON,
    CMD_SOLENOID_ON_PEAK_HOLD,
    CMD_SOLENOID_OFF,
    CMD_SOLENOID_SET_HOLD_DUTY,
    CMD_CANBUS_SEND_MSG,
    CMD_RS485_SEND_MSG,
    CMD_RS232_SEND_MSG,
    CMD_IO2_PULSE_MS,
    CMD_I2C_TRANSFER,           // generic write / read / write->read
    CMD_I2C_SCAN                // probe 0x08..0x77, report which addresses ACK


} UartCommands_e;

typedef struct{
    uint8_t 	red;
    uint8_t 	green;
    uint8_t 	blue;

} Led_t;

typedef struct{
    uint32_t baudrate;
    uint8_t slave_addr;
    uint8_t data_length;
    uint8_t data[16];

}Rs485_t;

typedef struct{
    uint32_t baudrate;
    uint8_t data_length;
    uint8_t data[16];

}Rs232_t;

typedef struct{

    uint32_t Identifier;
    uint32_t IdType;
    uint32_t TxFrameType;
    uint32_t DataLength;
    uint8_t Data[8];

}Canbus_t;

/* ============================================================================
 *  I2C
 * ==========================================================================*/
#define I2C_MAX_DATA_LEN    16

typedef enum: uint8_t{
    I2C_OP_WRITE,               // START addr+W, [reg], data..., STOP
    I2C_OP_READ,                // START addr+R, data..., STOP          (or Mem_Read if reg_addr_size > 0)
    I2C_OP_WRITE_READ,          // write data, REPEATED START, read read_length bytes
    I2C_OP_BIT_SET,             // board reads 1 byte, sets bit write_data[0] (0-7), writes it back
    I2C_OP_BIT_CLEAR            // same, clears the bit. Result data = [old value, new value]
} I2cOperation_e;

typedef enum: uint8_t{
    I2C_REG_ADDR_NONE   = 0,    // plain Master_Transmit / Master_Receive
    I2C_REG_ADDR_8BIT   = 1,    // HAL_I2C_Mem_xxx, I2C_MEMADD_SIZE_8BIT
    I2C_REG_ADDR_16BIT  = 2     // HAL_I2C_Mem_xxx, I2C_MEMADD_SIZE_16BIT (EEPROMs)
} I2cRegAddrSize_e;

typedef enum: uint8_t{
    I2C_SPEED_100K,
    I2C_SPEED_400K,
    I2C_SPEED_1M
} I2cSpeed_e;

/* GUI -> BOARD payload for CMD_I2C_TRANSFER / CMD_I2C_SCAN (scan uses speed + timeout_ms only).
 * Fields are ordered so every member is naturally aligned -> no padding,
 * identical layout on x86 (Qt) and Cortex-M0+ (firmware). sizeof == 26. */
typedef struct{
    uint8_t     operation;                  // I2cOperation_e
    uint8_t     slave_addr;                 // 7-bit address (firmware shifts << 1 for HAL)
    uint8_t     reg_addr_size;              // I2cRegAddrSize_e
    uint8_t     speed;                      // I2cSpeed_e
    uint16_t    reg_addr;                   // ignored when reg_addr_size == NONE
    uint16_t    timeout_ms;                 // 0 -> firmware default
    uint8_t     write_length;               // bytes valid in write_data[]
    uint8_t     read_length;                // bytes to read back
    uint8_t     write_data[I2C_MAX_DATA_LEN];

}I2c_t;

/* ============================================================================
 *  GUI -> BOARD packet   (firmware side: UartPacketRx_t in app.h)
 * ==========================================================================*/
typedef struct __attribute__((packed)){

    UartCommands_e  command;
    union{
        Canbus_t    canBus;
        Rs485_t     rs485;
        Rs232_t     rs232;
        I2c_t       i2c;
    } payload_u;
    uint16_t        data[4];
    uint32_t        checksum;

}   UartPacketTx_t;


/* ============================================================================
 *  BOARD -> GUI : response IDs
 * ==========================================================================*/
#define BOARD_PACKET_SYNC   0xAA    // first byte of every board -> PC packet

typedef enum: uint8_t{
    RSP_ACK,                    // generic "command executed", status only
    RSP_I2C_TRANSFER_RESULT,    // payload_u.i2cResult
    RSP_I2C_SCAN_RESULT,        // payload_u.i2cScan
    RSP_ECHO                    // payload_u.echo = our command, exactly as the board received it
} UartResponses_e;

/* Same numbering as HAL_StatusTypeDef */
typedef enum: uint8_t{
    STATUS_OK       = 0,
    STATUS_ERROR    = 1,
    STATUS_BUSY     = 2,
    STATUS_TIMEOUT  = 3
} BoardStatus_e;

/* Common HAL_I2C_GetError() bits, for decoding error_code in the GUI */
#define I2C_ERR_NONE        0x00u
#define I2C_ERR_BERR        0x01u   // bus error
#define I2C_ERR_ARLO        0x02u   // arbitration lost
#define I2C_ERR_AF          0x04u   // NACK (acknowledge failure)
#define I2C_ERR_OVR         0x08u   // overrun
#define I2C_ERR_DMA         0x10u
#define I2C_ERR_TIMEOUT     0x20u

/* sizeof == 24 */
typedef struct{
    uint8_t     operation;                  // echo of request I2cOperation_e
    uint8_t     slave_addr;                 // echo, 7-bit
    uint8_t     status;                     // BoardStatus_e (HAL return value)
    uint8_t     data_length;                // bytes valid in data[] (read ops)
    uint32_t    error_code;                 // HAL_I2C_GetError() -> I2C_ERR_xxx
    uint8_t     data[I2C_MAX_DATA_LEN];     // bytes read from the slave

}I2cResult_t;

/* sizeof == 20. Bit n of addr_bitmap set -> 7-bit address n ACKed.
 * addr_bitmap[n / 8] & (1 << (n % 8)) */
typedef struct{
    uint8_t     status;                     // BoardStatus_e for the scan as a whole
    uint8_t     found_count;
    uint8_t     reserved[2];
    uint8_t     addr_bitmap[16];            // 128 bits = addresses 0x00..0x7F

}I2cScanResult_t;

/* ============================================================================
 *  BOARD -> GUI packet   (firmware side: UartPacketTx_t in app.h)
 *  4-byte header keeps payload_u 4-byte aligned on the Cortex-M0+. sizeof == 52.
 * ==========================================================================*/
typedef struct __attribute__((packed)){

    uint8_t         sync;                   // BOARD_PACKET_SYNC
    UartResponses_e response;
    UartCommands_e  source_command;         // which command this answers
    uint8_t         reserved;
    union{
        I2cResult_t     i2cResult;
        I2cScanResult_t i2cScan;
        UartPacketTx_t  echo;               // 41 bytes -> union padded to 44
    } payload_u;
    uint32_t        checksum;               // XOR of all 32-bit words before it

}   UartPacketRx_t;


/* Catch layout drift between GUI and firmware at compile time */
static_assert(sizeof(I2c_t)           == 26, "I2c_t size changed - update firmware");
static_assert(sizeof(I2cResult_t)     == 24, "I2cResult_t size changed - update firmware");
static_assert(sizeof(I2cScanResult_t) == 20, "I2cScanResult_t size changed - update firmware");
static_assert(sizeof(UartPacketTx_t)  == 41, "UartPacketTx_t size changed - update firmware");
static_assert(sizeof(UartPacketRx_t)  == 52, "UartPacketRx_t size changed - update firmware");


#endif // SERIALDEFINES_H
