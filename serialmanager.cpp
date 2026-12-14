#include "serialmanager.h"
#include <cstddef>
#include <cstring>

SerialManager::SerialManager(QObject *parent)
    : QObject{parent}
{
    serialPort = new QSerialPort(this);
    connect(serialPort, &QSerialPort::readyRead, this, &SerialManager::onReadyRead);
}

bool SerialManager::openPort(QString portName, int baudRate)
{
    serialPort->setPortName     (portName);
    serialPort->setBaudRate     (baudRate);
    serialPort->setDataBits     (QSerialPort::Data8);
    serialPort->setParity       (QSerialPort::NoParity);
    serialPort->setStopBits     (QSerialPort::OneStop);
    serialPort->setFlowControl  (QSerialPort::NoFlowControl);

    if (serialPort->open(QIODevice::ReadWrite)) {
        serialPort->clear(QSerialPort::AllDirections);
        return true;
    }
    else
    {
        // Emit the error so MainWindow can show it
//        emit errorOccurred(serialPort->errorString());
        qDebug() << serialPort->errorString();
        return false;
    }
}

void SerialManager::closePort()
{
    serialPort->close();
    rxBuffer.clear();
    rxResyncing = false;

}

QStringList SerialManager::get_com_ports(){

    const auto serialPortsInfo = QSerialPortInfo::availablePorts();
    QStringList portsList;
    for(const auto &port: serialPortsInfo){
        portsList.append(port.portName());
    }
    portsList.sort();
    return portsList;
}


void SerialManager::sendPacket(UartPacketTx_t &packet)
{

    if (false == (serialPort && serialPort->isOpen()))
    {
        emit logMessage("Not connected - " + commandName(packet.command) + " not sent.");
        return;
    }

    calc_checksum(packet);      // must run BEFORE the bytes are copied, otherwise checksum is never sent
    QByteArray data = QByteArray(reinterpret_cast<const char*>(&packet), sizeof(UartPacketTx_t));

    if (serialPort->write(data) != data.size())
    {
        emit logMessage("Write failed - " + commandName(packet.command) + ": " + serialPort->errorString());
        return;
    }

    emit packetSent(describePacket(packet));
}

QString SerialManager::hexBytes(const uint8_t *data, int len)
{
    QStringList bytes;
    for (int i = 0; i < len; ++i)
        bytes << QString("%1").arg(data[i], 2, 16, QChar('0')).toUpper();
    return bytes.isEmpty() ? QString("-") : bytes.join(' ');
}

QString SerialManager::commandName(UartCommands_e cmd)
{
    switch (cmd)
    {
    case CMD_DC_MOTOR_SET_SPEED:     return "DC_MOTOR_SET_SPEED";
    case CMD_DC_MOTOR_ROTATE_CW:     return "DC_MOTOR_ROTATE_CW";
    case CMD_DC_MOTOR_ROTATE_CCW:    return "DC_MOTOR_ROTATE_CCW";
    case CMD_DC_MOTOR_STOP:          return "DC_MOTOR_STOP";
    case CMD_SERVO_SET_PARAMS:       return "SERVO_SET_PARAMS";
    case CMD_SERVO_GO_TO_POSITION:   return "SERVO_GO_TO_POSITION";
    case CMD_LED_SET_COLOR_SINGLE:   return "LED_SET_COLOR_SINGLE";
    case CMD_LED_SET_COLOR_ALL:      return "LED_SET_COLOR_ALL";
    case CMD_LED_SET_INDEX:          return "LED_SET_INDEX";
    case CMD_SOLENOID_ON:            return "SOLENOID_ON";
    case CMD_SOLENOID_ON_PEAK_HOLD:  return "SOLENOID_ON_PEAK_HOLD";
    case CMD_SOLENOID_OFF:           return "SOLENOID_OFF";
    case CMD_SOLENOID_SET_HOLD_DUTY: return "SOLENOID_SET_HOLD_DUTY";
    case CMD_CANBUS_SEND_MSG:        return "CANBUS_SEND_MSG";
    case CMD_RS485_SEND_MSG:         return "RS485_SEND_MSG";
    case CMD_RS232_SEND_MSG:         return "RS232_SEND_MSG";
    case CMD_IO2_PULSE_MS:           return "IO2_PULSE_MS";
    case CMD_I2C_TRANSFER:           return "I2C_TRANSFER";
    case CMD_I2C_SCAN:               return "I2C_SCAN";
    }
    return QString("UNKNOWN(%1)").arg(static_cast<int>(cmd));
}

QString SerialManager::describePacket(const UartPacketTx_t &p, const QString &prefix)
{
    // Copy the union out of the packed struct before taking pointers into it
    const Canbus_t can   = p.payload_u.canBus;
    const Rs485_t  rs485 = p.payload_u.rs485;
    const Rs232_t  rs232 = p.payload_u.rs232;
    const I2c_t    i2c   = p.payload_u.i2c;
    const uint16_t d0 = p.data[0], d1 = p.data[1], d2 = p.data[2], d3 = p.data[3];

    QString details;

    switch (p.command)
    {
    case CMD_DC_MOTOR_SET_SPEED:
    case CMD_DC_MOTOR_ROTATE_CW:
    case CMD_DC_MOTOR_ROTATE_CCW:
        details = QString("Speed: %1").arg(d0);
        break;

    case CMD_SERVO_SET_PARAMS:
        details = QString("Min ticks: %1, Max ticks: %2, Max angle: %3").arg(d0).arg(d1).arg(d2);
        break;

    case CMD_SERVO_GO_TO_POSITION:
        details = QString("Position: %1 deg").arg(d0);
        break;

    case CMD_LED_SET_COLOR_SINGLE:
        details = QString("Index: %1, R: %2, G: %3, B: %4").arg(d0).arg(d1).arg(d2).arg(d3);
        break;

    case CMD_LED_SET_COLOR_ALL:
    case CMD_LED_SET_INDEX:
        details = QString("Data: %1, %2, %3, %4").arg(d0).arg(d1).arg(d2).arg(d3);
        break;

    case CMD_SOLENOID_SET_HOLD_DUTY:
        details = QString("Hold duty: %1").arg(d0);
        break;

    case CMD_CANBUS_SEND_MSG:
    {
        const bool ext = can.IdType != 0;
        const bool rtr = can.TxFrameType != 0;
        const int  dlc = qMin<int>(can.DataLength, 8);
        details = QString("ID: 0x%1 (%2), %3, DLC: %4")
                      .arg(can.Identifier, ext ? 8 : 3, 16, QChar('0')).arg(QString(ext ? "Extended" : "Standard"))
                      .arg(QString(rtr ? "Remote" : "Data")).arg(can.DataLength);
        if (!rtr)
            details += ", Data: " + hexBytes(can.Data, dlc);
        break;
    }

    case CMD_RS485_SEND_MSG:
        details = QString("Baud: %1, Slave ID: %2, Len: %3, Data: %4")
                      .arg(rs485.baudrate).arg(rs485.slave_addr).arg(rs485.data_length)
                      .arg(hexBytes(rs485.data, qMin<int>(rs485.data_length, 16)));
        break;

    case CMD_RS232_SEND_MSG:
        details = QString("Baud: %1, Len: %2, Data: %3")
                      .arg(rs232.baudrate).arg(rs232.data_length)
                      .arg(hexBytes(rs232.data, qMin<int>(rs232.data_length, 16)));
        break;

    case CMD_IO2_PULSE_MS:
        details = QString("Pulse: %1 ms").arg(d0);
        break;

    case CMD_I2C_TRANSFER:
    {
        static const char *ops[]    = {"Write", "Read", "Write->Read", "Set bit", "Clear bit"};
        static const char *speeds[] = {"100 kHz", "400 kHz", "1 MHz"};
        const QString op    = i2c.operation < 5 ? ops[i2c.operation]    : QString("op %1").arg(i2c.operation);
        const QString speed = i2c.speed     < 3 ? speeds[i2c.speed]     : QString("speed %1").arg(i2c.speed);

        details = QString("%1, Addr: 0x%2, %3").arg(op).arg(i2c.slave_addr, 2, 16, QChar('0')).arg(speed);

        if (i2c.reg_addr_size == I2C_REG_ADDR_8BIT)
            details += QString(", Reg: 0x%1").arg(i2c.reg_addr & 0xFF, 2, 16, QChar('0'));
        else if (i2c.reg_addr_size == I2C_REG_ADDR_16BIT)
            details += QString(", Reg: 0x%1").arg(i2c.reg_addr, 4, 16, QChar('0'));

        if (i2c.operation == I2C_OP_BIT_SET || i2c.operation == I2C_OP_BIT_CLEAR)
            details += QString(", Bit: %1").arg(i2c.write_data[0]);
        else {
            if (i2c.operation != I2C_OP_READ)
                details += QString(", Write[%1]: %2").arg(i2c.write_length)
                               .arg(hexBytes(i2c.write_data, qMin<int>(i2c.write_length, I2C_MAX_DATA_LEN)));
            if (i2c.operation != I2C_OP_WRITE)
                details += QString(", Read len: %1").arg(i2c.read_length);
        }

        details += QString(", Timeout: %1 ms").arg(i2c.timeout_ms);
        break;
    }

    case CMD_I2C_SCAN:
    {
        static const char *speeds[] = {"100 kHz", "400 kHz", "1 MHz"};
        details = QString("Range 0x08-0x77, %1").arg(i2c.speed < 3 ? speeds[i2c.speed] : "?");
        break;
    }

    default:    // DC_MOTOR_STOP, SOLENOID_ON / OFF / PEAK_HOLD: no parameters
        break;
    }

    QString line = prefix + commandName(p.command);
    if (!details.isEmpty())
        line += "  |  " + details;
    return line;
}

void SerialManager::calc_checksum(UartPacketTx_t &packet)
{
    uint32_t checksum = 0;

    // 1. XOR command byte
    checksum ^= packet.command;

    switch (packet.command)
    {
    case CMD_CANBUS_SEND_MSG:
    {
        checksum ^= packet.payload_u.canBus.Identifier;
        checksum ^= packet.payload_u.canBus.IdType;
        checksum ^= packet.payload_u.canBus.TxFrameType;
        checksum ^= packet.payload_u.canBus.DataLength;

        for (int i = 0; i < 8; i++)
        {
            checksum ^= packet.payload_u.canBus.Data[i];
        }
        break;
    }

    case CMD_RS485_SEND_MSG:
    {
        checksum ^= packet.payload_u.rs485.baudrate;
        checksum ^= packet.payload_u.rs485.slave_addr;
        checksum ^= packet.payload_u.rs485.data_length;

        for (int i = 0; i < 16; i++)
        {
            checksum ^= packet.payload_u.rs485.data[i];
        }
        break;
    }

    case CMD_RS232_SEND_MSG:
    {
        checksum ^= packet.payload_u.rs232.baudrate;
        checksum ^= packet.payload_u.rs232.data_length;

        for (int i = 0; i < 16; i++)
        {
            checksum ^= packet.payload_u.rs232.data[i];
        }
        break;
    }

    case CMD_I2C_TRANSFER:
    case CMD_I2C_SCAN:
    {
        checksum ^= packet.payload_u.i2c.operation;
        checksum ^= packet.payload_u.i2c.slave_addr;
        checksum ^= packet.payload_u.i2c.reg_addr_size;
        checksum ^= packet.payload_u.i2c.speed;
        checksum ^= packet.payload_u.i2c.reg_addr;
        checksum ^= packet.payload_u.i2c.timeout_ms;
        checksum ^= packet.payload_u.i2c.write_length;
        checksum ^= packet.payload_u.i2c.read_length;

        for (int i = 0; i < I2C_MAX_DATA_LEN; i++)
        {
            checksum ^= packet.payload_u.i2c.write_data[i];
        }
        break;
    }

    default:
        // For standard motor/LED legacy commands that do not use payload_u
        break;
    }

    checksum ^= packet.data[0];
    checksum ^= packet.data[1];
    checksum ^= packet.data[2];
    checksum ^= packet.data[3];

    // Assign result back to packet
    packet.checksum = checksum;
}

//void MainWindow::readData() {
//    // Append available data to rxBuffer
//    //    rxBuffer += serialPort.readAll();
//    //    rxBuffer += serialPort.read(sizeof(UartPacketRx_t));

//    // Process the rxBuffer only if it contains a full message
//    while (rxBuffer.size() >= sizeof(UartPacketRx_t)) {

//        memcpy(&uartPacketRx, rxBuffer.constData(), sizeof(UartPacketRx_t));

//        if (true == check_sum()) {
//            processData();
//            //            serialPort.clear(QSerialPort::AllDirections);
//        } else {
//            qDebug() << "Checksum failed.";
//        }
//        rxBuffer.remove(0, sizeof(UartPacketRx_t));
//    }
//}


/* ============================================================================
 *  BOARD -> PC
 * ==========================================================================*/
uint32_t SerialManager::calcRxChecksum(const UartPacketRx_t &packet)
{
    // Same as firmware: XOR of every 32-bit word before the checksum field (both sides little-endian)
    const uint8_t *bytes = reinterpret_cast<const uint8_t*>(&packet);
    uint32_t checksum = 0;
    for (size_t i = 0; i < offsetof(UartPacketRx_t, checksum); i += 4)
    {
        uint32_t word;
        memcpy(&word, &bytes[i], 4);
        checksum ^= word;
    }
    return checksum;
}

void SerialManager::onReadyRead()
{
    rxBuffer += serialPort->readAll();
    const int packetSize = static_cast<int>(sizeof(UartPacketRx_t));

    while (rxBuffer.size() >= packetSize)
    {
        // Align to the sync byte
        const int syncIdx = rxBuffer.indexOf(static_cast<char>(BOARD_PACKET_SYNC));
        if (syncIdx < 0) { rxBuffer.clear(); break; }
        if (syncIdx > 0) { rxBuffer.remove(0, syncIdx); continue; }

        UartPacketRx_t packet;
        memcpy(&packet, rxBuffer.constData(), packetSize);

        if (calcRxChecksum(packet) != packet.checksum)
        {
            // 0xAA was a data byte, not a real start - skip it and look for the next one
            if (!rxResyncing)
                emit logMessage("RX checksum error - resyncing");
            rxResyncing = true;
            rxBuffer.remove(0, 1);
            continue;
        }

        rxResyncing = false;
        rxBuffer.remove(0, packetSize);
        emit packetReceived(describeResponse(packet));
    }
}

static QString statusName(uint8_t status)
{
    switch (status)
    {
    case STATUS_OK:      return "OK";
    case STATUS_ERROR:   return "ERROR";
    case STATUS_BUSY:    return "BUSY";
    case STATUS_TIMEOUT: return "TIMEOUT";
    }
    return QString("status %1").arg(status);
}

static QString i2cErrorText(uint32_t err)
{
    QStringList bits;
    if (err & I2C_ERR_AF)      bits << "NACK";
    if (err & I2C_ERR_BERR)    bits << "bus error";
    if (err & I2C_ERR_ARLO)    bits << "arbitration lost";
    if (err & I2C_ERR_OVR)     bits << "overrun";
    if (err & I2C_ERR_DMA)     bits << "DMA";
    if (err & I2C_ERR_TIMEOUT) bits << "timeout";
    if (bits.isEmpty() && err) bits << QString("0x%1").arg(err, 0, 16);
    return bits.join(", ");
}

QString SerialManager::describeResponse(const UartPacketRx_t &p)
{
    switch (p.response)
    {
    case RSP_ECHO:
    {
        const UartPacketTx_t echo = p.payload_u.echo;
        return describePacket(echo, "RX  ECHO  ");
    }

    case RSP_I2C_TRANSFER_RESULT:
    {
        const I2cResult_t r = p.payload_u.i2cResult;
        static const char *ops[] = {"Write", "Read", "Write->Read", "Set bit", "Clear bit"};
        QString line = QString("RX  I2C_RESULT  |  %1, Addr: 0x%2, Status: %3")
                           .arg(r.operation < 5 ? ops[r.operation] : "?")
                           .arg(r.slave_addr, 2, 16, QChar('0'))
                           .arg(statusName(r.status));
        if (r.error_code)
            line += " (" + i2cErrorText(r.error_code) + ")";
        const bool bitOp = (r.operation == I2C_OP_BIT_SET || r.operation == I2C_OP_BIT_CLEAR);
        if (bitOp && r.status == STATUS_OK && r.data_length >= 2)
            line += QString(", Old: 0x%1 -> New: 0x%2").arg(hexBytes(&r.data[0], 1), hexBytes(&r.data[1], 1));
        else if (r.status == STATUS_OK && r.data_length > 0)
            line += QString(", Data[%1]: %2").arg(r.data_length)
                        .arg(hexBytes(r.data, qMin<int>(r.data_length, I2C_MAX_DATA_LEN)));
        return line;
    }

    case RSP_I2C_SCAN_RESULT:
    {
        const I2cScanResult_t r = p.payload_u.i2cScan;
        QStringList found;
        for (int a = 0; a < 128; ++a)
            if (r.addr_bitmap[a >> 3] & (1u << (a & 7)))
                found << QString("0x%1").arg(a, 2, 16, QChar('0'));
        if (found.isEmpty())
            return "RX  I2C_SCAN_RESULT  |  No devices found";
        return QString("RX  I2C_SCAN_RESULT  |  %1 device(s): %2").arg(found.size()).arg(found.join(' '));
    }

    case RSP_ACK:
        return "RX  ACK  |  " + commandName(p.source_command);
    }

    return QString("RX  UNKNOWN RESPONSE (%1)").arg(static_cast<int>(p.response));
}
