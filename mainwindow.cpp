#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include <QTime>
#include <QSignalBlocker>

uint16_t dc_motor_speed = 0;

static const QString LOG_COLOR_TX    = "#1B8A2E";   // green
static const QString LOG_COLOR_RX    = "#1565C0";   // blue
static const QString LOG_COLOR_ECHO  = "#E65100";   // orange
static const QString LOG_COLOR_ERROR = "#C62828";   // red

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    gui_init();
    //QObject::connect(&serialPort, &QSerialPort::readyRead, this, &MainWindow::readData);

}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::gui_init(){

    this->serialManager = new SerialManager(this);
    this->uartPacketTx = {};

    // Comms window: TX green, echo orange, other RX blue, errors red
    connect(serialManager, &SerialManager::packetSent,     this, [this](const QString &t){ appendLog(t, LOG_COLOR_TX);    });
    connect(serialManager, &SerialManager::packetReceived, this, [this](const QString &t){
        appendLog(t, t.startsWith("RX  ECHO") ? LOG_COLOR_ECHO : LOG_COLOR_RX);
    });
    connect(serialManager, &SerialManager::logMessage,     this, [this](const QString &t){ appendLog(t, LOG_COLOR_ERROR); });

    ui->le_led_index->setText("0");
    ui->le_led_red_val->setText("0");
    ui->le_led_green_val->setText("0");
    ui->le_led_blue_val->setText("0");
    ui->le_servo_maxAngle->setText("270");
    ui->le_servo_minTicks->setText("500");
    ui->le_servo_maxTicks->setText("2500");
    ui->can_dlc_cb->addItems({"0", "1", "2", "3", "4", "5", "6", "7", "8"});
    ui->can_dlc_cb->setCurrentIndex(8); // Selects '8' by default
    ui->can_frame_type_cb->addItems({"Data Frame", "Remote Frame (RTR)"});
    ui->can_frame_type_cb->setCurrentIndex(0); // Set default choice to "Data Frame" (Index 0)
    ui->can_id_type_cb->addItems({"Standard 11-Bit", "Extended 29-Bit"});
    ui->can_id_type_cb->setCurrentIndex(0);
    ui->rs232_baudrate_cb->addItems({"9600","19200", "38400", "57600", "115200"});
    ui->rs232_baudrate_cb->setCurrentIndex(4);
    ui->rs232_data_length_cb->addItems({"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"});
    ui->rs232_data_length_cb->setCurrentIndex(15);
    ui->rs485_data_length_cb->addItems({"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"});
    ui->rs485_data_length_cb->setCurrentIndex(15);
    ui->rs485_baudrate_cb->addItems({"9600","19200", "38400", "57600", "115200"});
    ui->rs485_baudrate_cb->setCurrentIndex(4);

    // I2C - combo order must match the enums in serialDefines.h (index == value sent)
    ui->i2c_operation_cb->addItems({"Write", "Read", "Write -> Read"});     // I2cOperation_e
    ui->i2c_operation_cb->setCurrentIndex(I2C_OP_WRITE);
    ui->i2c_reg_size_cb->addItems({"None", "8-bit", "16-bit"});             // I2cRegAddrSize_e
    ui->i2c_reg_size_cb->setCurrentIndex(I2C_REG_ADDR_8BIT);     // most I2C chips use 8-bit register addresses
    ui->i2c_speed_cb->addItems({"100 kHz", "400 kHz", "1 MHz"});            // I2cSpeed_e
    ui->i2c_speed_cb->setCurrentIndex(I2C_SPEED_100K);
    ui->i2c_read_len_sb->setRange(0, I2C_MAX_DATA_LEN);
    ui->i2c_read_len_sb->setValue(1);
    ui->i2c_timeout_le->setText("100");
    ui->i2c_addr_le->setPlaceholderText("hex, 7-bit  e.g. 50");
    ui->i2c_reg_le->setPlaceholderText("hex  e.g. 10 / 0010");
    ui->i2c_data_le->setPlaceholderText("hex bytes  e.g. 01 A5 FF");

    // I2C continuous send: repeats the I2C transfer every N ms while the toggle is on
    ui->i2c_continuous_le_2->setText("1000");
    ui->i2c_continuous_le_2->setPlaceholderText("interval [ms]");
    ui->i2c_continuous_on->setCheckable(true);
    i2cContinuousTimer = new QTimer(this);
    connect(i2cContinuousTimer, &QTimer::timeout, this, [this](){
        if (!serialManager->isOpen())
            stopI2cContinuous("port disconnected");
        else if (!sendI2cTransfer())
            stopI2cContinuous("invalid I2C fields");    // the reason is already logged in red
    });

    // Fast continuous sending fills the log quickly - keep only the latest lines
    ui->te_commsWindow->document()->setMaximumBlockCount(2000);


//    for(int i=0; i<8; i++){
//        uartPacketTx.payload_u.canBus.Data[i] = 0;
//    }

    refresh_ports();

}

void MainWindow::appendLog(const QString &text, const QString &color)
{
    // Every line gets an explicit colour so it never inherits the previous line's
    const QString c    = color.isEmpty() ? ui->te_commsWindow->palette().color(QPalette::Text).name() : color;
    const QString line = QTime::currentTime().toString("[HH:mm:ss.zzz]  ") + text;
    ui->te_commsWindow->append(QString("<span style=\"color:%1; white-space:pre;\">%2</span>")
                                   .arg(c, line.toHtmlEscaped()));
}

void MainWindow::refresh_ports()
{
    QStringList portsList = this->serialManager->get_com_ports();
    ui->cb_portslist->clear();
    ui->cb_portslist->addItems(portsList);

}

void MainWindow::on_pb_connect_clicked()
{
    static uint8_t isConnectedFlag = 0;

    if(isConnectedFlag == 0)
    {
        if(true == this->serialManager->openPort(ui->cb_portslist->currentText(), 115200))
        {
            ui->pb_connect->setText("Disconnect");
            appendLog("Connected Successfuly.");
            isConnectedFlag = 1;
        }
    }
    else
    {
        if (i2cContinuousTimer->isActive())
            stopI2cContinuous("port disconnected");
        serialManager->closePort();
        ui->pb_connect->setText("Connect");
        appendLog("Disconnected.");
         isConnectedFlag = 0;
    }

}


void MainWindow::on_pb_rotate_ccw_pressed()
{
    uartPacketTx.command = CMD_DC_MOTOR_ROTATE_CCW;
    dc_motor_speed = static_cast<uint16_t>(ui->le_dc_motor_speed->text().toUInt());
    uartPacketTx.data[0] = dc_motor_speed;
    serialManager->sendPacket(uartPacketTx);
}


void MainWindow::on_pb_rotate_cw_pressed()
{
    uartPacketTx.command = CMD_DC_MOTOR_ROTATE_CW;
    dc_motor_speed = static_cast<uint16_t>(ui->le_dc_motor_speed->text().toUInt());
    uartPacketTx.data[0] = dc_motor_speed;
    serialManager->sendPacket(uartPacketTx);
}


void MainWindow::on_pb_rotate_ccw_released()
{
    uartPacketTx.command = CMD_DC_MOTOR_STOP;
    serialManager->sendPacket(uartPacketTx);
}


void MainWindow::on_pb_rotate_cw_released()
{
    uartPacketTx.command = CMD_DC_MOTOR_STOP;
    serialManager->sendPacket(uartPacketTx);
}


void MainWindow::on_pb_refresh_clicked()
{
    refresh_ports();
}

void MainWindow::on_pb_refresh_2_clicked()
{
    ui->te_commsWindow->clear();
}


void MainWindow::on_hs_speed_sliderMoved(int position)
{
    ui->le_dc_motor_speed->setText(QString::number(ui->hs_speed->value()));
}


void MainWindow::on_le_dc_motor_speed_textChanged(const QString &arg1)
{
    ui->hs_speed->setSliderPosition((ui->le_dc_motor_speed->text().toInt()));
}


void MainWindow::on_dial_servo_valueChanged(int value)
{
    ui->le_servo_pos->setText(QString::number(ui->dial_servo->value()));
}


void MainWindow::on_le_servo_pos_textChanged(const QString &arg1)
{
    ui->dial_servo->setSliderPosition(ui->le_servo_pos->text().toInt());
}


void MainWindow::on_pb_set_single_led_clicked()
{
    uartPacketTx.command = CMD_LED_SET_COLOR_SINGLE;
    uartPacketTx.data[0] = static_cast<uint16_t>(ui->le_led_index->text().toUInt()); // INDEX
    uartPacketTx.data[1] = static_cast<uint16_t>(ui->le_led_red_val->text().toUInt()); // RED
    uartPacketTx.data[2] = static_cast<uint16_t>(ui->le_led_green_val->text().toUInt()); // GREEN
    uartPacketTx.data[3] = static_cast<uint16_t>(ui->le_led_blue_val->text().toUInt()); // BLUE
    serialManager->sendPacket(uartPacketTx);
}


void MainWindow::on_pb_servoParam_clicked()
{
    uint16_t servoData[3] = {0};
    servoData[0] = ui->le_servo_minTicks->text().toUInt();
    servoData[1] = ui->le_servo_maxTicks->text().toUInt();
    servoData[2] = ui->le_servo_maxAngle->text().toUInt();
    for (int var = 0; var < 3; ++var) {
         uartPacketTx.data[var] = servoData[var];
    }
    uartPacketTx.command = CMD_SERVO_SET_PARAMS;
    serialManager->sendPacket(uartPacketTx);
}


void MainWindow::on_pb_servoPos_clicked()
{
    uint16_t servoPos = ui->le_servo_pos->text().toUInt();
    uartPacketTx.data[0] = servoPos;
    uartPacketTx.command = CMD_SERVO_GO_TO_POSITION;
    serialManager->sendPacket(uartPacketTx);
}


void MainWindow::on_pb_solenoid_on_clicked()
{
    uartPacketTx.command = CMD_SOLENOID_ON;
    serialManager->sendPacket(uartPacketTx);
}


void MainWindow::on_pb_solenoid_off_clicked()
{
    uartPacketTx.command = CMD_SOLENOID_OFF;
    serialManager->sendPacket(uartPacketTx);
}


void MainWindow::on_pb_solenoid_peakhold_clicked()
{
    uartPacketTx.command = CMD_SOLENOID_ON_PEAK_HOLD;
    serialManager->sendPacket(uartPacketTx);
}


void MainWindow::on_pb_set_peakHold_duty_clicked()
{
    uartPacketTx.command = CMD_SOLENOID_SET_HOLD_DUTY;
    uint16_t duty = static_cast<uint16_t>(ui->le_peakHold_newDuty->text().toUInt());
    uartPacketTx.data[0] = duty;
    serialManager->sendPacket(uartPacketTx);
}

void MainWindow::on_pb_can_send_msg_clicked()
{
    uartPacketTx.command = CMD_CANBUS_SEND_MSG;
    uartPacketTx.payload_u.canBus.IdType = static_cast<uint8_t>(ui->can_id_type_cb->currentIndex());

    //Read CAN ID from line edit (interpreting hex text string, e.g. "123" or "18FF0001")
    bool ok = false;
    QString idStr = ui->can_id_le->text().trimmed();
    // Strip leading "0x" or "0X" if the user typed it
    if (idStr.startsWith("0x", Qt::CaseInsensitive)) {
         idStr.remove(0, 2);
    }
    uartPacketTx.payload_u.canBus.Identifier = idStr.toUInt(&ok, 16);
    uartPacketTx.payload_u.canBus.TxFrameType = static_cast<uint8_t>(ui->can_frame_type_cb->currentIndex()); // 0 = Data , 1= RTR
    uartPacketTx.payload_u.canBus.DataLength = static_cast<uint8_t>(ui->can_dlc_cb->currentIndex());

    memset(uartPacketTx.payload_u.canBus.Data, 0, sizeof(uartPacketTx.payload_u.canBus.Data));
    if (uartPacketTx.payload_u.canBus.TxFrameType == 0 && uartPacketTx.payload_u.canBus.DataLength > 0)
    {
         QString rawDataStr = ui->can_data_le->text().trimmed();

         // Split string by spaces, skipping empty entries
         QStringList hexByteList = rawDataStr.split(' ', Qt::SkipEmptyParts);

         // Convert hex strings to raw uint8_t bytes up to DLC length
         for (int i = 0; i < uartPacketTx.payload_u.canBus.DataLength && i < hexByteList.size() && i < 8; ++i)
         {
            bool byteOk = false;
            uint32_t byteVal = hexByteList.at(i).toUInt(&byteOk, 16);
            if (byteOk) {
                uartPacketTx.payload_u.canBus.Data[i] = static_cast<uint8_t>(byteVal);
            }
         }
    }

    serialManager->sendPacket(uartPacketTx);
}


void MainWindow::on_pb_rs485_send_msg_clicked()
{
    // 1. Clear packet payload & set command
    memset(&uartPacketTx, 0, sizeof(uartPacketTx));
    uartPacketTx.command = CMD_RS485_SEND_MSG;

    // 2. Read Baud Rate & Slave Target Address
    uartPacketTx.payload_u.rs485.baudrate = ui->rs485_baudrate_cb->currentText().toUInt();
    uartPacketTx.payload_u.rs485.slave_addr = static_cast<uint8_t>(ui->rs485_slaveID_le->text().toUInt());

    // 3. Read raw payload text string from line edit
    QString rawDataStr = ui->rs485_data_le->text().trimmed();
    QStringList hexByteList = rawDataStr.split(' ', Qt::SkipEmptyParts);

    // 4. Parse space-separated hex bytes up to maximum payload capacity (16 bytes)
    uint8_t len = 0;
    for (int i = 0; i < hexByteList.size() && i < 16; ++i)
    {
         bool byteOk = false;
         uint32_t byteVal = hexByteList.at(i).toUInt(&byteOk, 16);
         if (byteOk) {
            uartPacketTx.payload_u.rs485.data[i] = static_cast<uint8_t>(byteVal);
            len++;
         }
    }
    uartPacketTx.payload_u.rs485.data_length = len;

    // 5. Transmit packet over Serial
    serialManager->sendPacket(uartPacketTx);
}

void MainWindow::on_pb_rs232_send_msg_clicked()
{
    // 1. Clear packet payload & set command
    memset(&uartPacketTx, 0, sizeof(uartPacketTx));
    uartPacketTx.command = CMD_RS232_SEND_MSG;

    // 2. Read Baud Rate
    uartPacketTx.payload_u.rs232.baudrate = ui->rs232_baudrate_cb->currentText().toUInt();

    // 3. Read raw payload text string from line edit
    QString rawDataStr = ui->rs232_data_le->text().trimmed();
    QStringList hexByteList = rawDataStr.split(' ', Qt::SkipEmptyParts);

    // 4. Parse space-separated hex bytes up to maximum payload capacity (16 bytes)
    uint8_t len = 0;
    for (int i = 0; i < hexByteList.size() && i < 16; ++i)
    {
         bool byteOk = false;
         uint32_t byteVal = hexByteList.at(i).toUInt(&byteOk, 16);
         if (byteOk) {
            uartPacketTx.payload_u.rs232.data[i] = static_cast<uint8_t>(byteVal);
            len++;
         }
    }
    uartPacketTx.payload_u.rs232.data_length = len;

    // 5. Transmit packet over Serial
    serialManager->sendPacket(uartPacketTx);
}


void MainWindow::on_pb_io2_pulse_clicked()
{
    uartPacketTx.command = CMD_IO2_PULSE_MS;
    uint32_t pulseDurationMs = static_cast<uint16_t>(ui->io2_le_pulse_ms->text().toUInt());
    uartPacketTx.data[0] = pulseDurationMs;
    serialManager->sendPacket(uartPacketTx);
}



/* ============================================================================
 *  I2C
 * ==========================================================================*/

// Parse a hex number, "0x" prefix optional. Returns false if empty / invalid / above maxValue.
static bool parseHex(const QString &text, uint32_t maxValue, uint32_t &out)
{
    QString str = text.trimmed();
    if (str.startsWith("0x", Qt::CaseInsensitive))
        str.remove(0, 2);
    bool ok = false;
    const uint32_t value = str.toUInt(&ok, 16);
    if (!ok || value > maxValue)
        return false;
    out = value;
    return true;
}

// Fields shared by every I2C transfer: address, register, speed, timeout.
// Logs the problem in red and returns false if any is invalid.
bool MainWindow::readI2cCommonFields(I2c_t &i2c)
{
    i2c.reg_addr_size = static_cast<uint8_t>(ui->i2c_reg_size_cb->currentIndex());    // I2cRegAddrSize_e
    i2c.speed         = static_cast<uint8_t>(ui->i2c_speed_cb->currentIndex());       // I2cSpeed_e

    // Slave address: 7-bit
    uint32_t value = 0;
    if (!parseHex(ui->i2c_addr_le->text(), 0x7F, value)) {
        appendLog("I2C: invalid slave address - enter a 7-bit hex value (00-7F)", LOG_COLOR_ERROR);
        return false;
    }
    i2c.slave_addr = static_cast<uint8_t>(value);

    // Register address: only when a size is selected
    if (i2c.reg_addr_size != I2C_REG_ADDR_NONE) {
        const uint32_t maxReg = (i2c.reg_addr_size == I2C_REG_ADDR_8BIT) ? 0xFF : 0xFFFF;
        if (!parseHex(ui->i2c_reg_le->text(), maxReg, value)) {
            appendLog(QString("I2C: invalid register address - enter hex 0-%1")
                          .arg(maxReg, 0, 16).toUpper(), LOG_COLOR_ERROR);
            return false;
        }
        i2c.reg_addr = static_cast<uint16_t>(value);
    }

    // Timeout: empty -> firmware default (100 ms)
    bool ok = true;
    const QString timeoutStr = ui->i2c_timeout_le->text().trimmed();
    const uint32_t timeout = timeoutStr.isEmpty() ? 0 : timeoutStr.toUInt(&ok);
    if (!ok || timeout > 0xFFFF) {
        appendLog("I2C: invalid timeout - enter 0-65535 ms", LOG_COLOR_ERROR);
        return false;
    }
    i2c.timeout_ms = static_cast<uint16_t>(timeout);
    return true;
}

bool MainWindow::sendI2cTransfer()
{
    memset(&uartPacketTx, 0, sizeof(uartPacketTx));
    uartPacketTx.command = CMD_I2C_TRANSFER;

    I2c_t i2c = {};
    i2c.operation = static_cast<uint8_t>(ui->i2c_operation_cb->currentIndex());       // I2cOperation_e
    if (!readI2cCommonFields(i2c))
        return false;

    uint32_t value = 0;

    // Write data: not used by a plain Read
    if (i2c.operation != I2C_OP_READ) {
        const QStringList hexByteList = ui->i2c_data_le->text().split(' ', Qt::SkipEmptyParts);
        if (hexByteList.size() > I2C_MAX_DATA_LEN) {
            appendLog(QString("I2C: too many write bytes (%1) - max %2")
                          .arg(hexByteList.size()).arg(I2C_MAX_DATA_LEN), LOG_COLOR_ERROR);
            return false;
        }
        for (int i = 0; i < hexByteList.size(); ++i) {
            if (!parseHex(hexByteList.at(i), 0xFF, value)) {
                appendLog("I2C: invalid write byte '" + hexByteList.at(i) + "'", LOG_COLOR_ERROR);
                return false;
            }
            i2c.write_data[i] = static_cast<uint8_t>(value);
        }
        i2c.write_length = static_cast<uint8_t>(hexByteList.size());
    }

    // Read length: not used by a plain Write
    if (i2c.operation != I2C_OP_WRITE)
        i2c.read_length = static_cast<uint8_t>(ui->i2c_read_len_sb->value());

    // Nothing to do on the bus?
    if (i2c.operation == I2C_OP_WRITE && i2c.write_length == 0 && i2c.reg_addr_size == I2C_REG_ADDR_NONE) {
        appendLog("I2C: nothing to write - enter write data or a register address", LOG_COLOR_ERROR);
        return false;
    }
    if (i2c.operation != I2C_OP_WRITE && i2c.read_length == 0) {
        appendLog("I2C: read length is 0", LOG_COLOR_ERROR);
        return false;
    }

    uartPacketTx.payload_u.i2c = i2c;
    serialManager->sendPacket(uartPacketTx);
    return true;
}

// Set or clear one bit (0-7) of the register: the board reads it, changes the bit, writes it back
void MainWindow::sendI2cBitOp(bool set)
{
    memset(&uartPacketTx, 0, sizeof(uartPacketTx));
    uartPacketTx.command = CMD_I2C_TRANSFER;

    I2c_t i2c = {};
    i2c.operation = set ? I2C_OP_BIT_SET : I2C_OP_BIT_CLEAR;
    if (!readI2cCommonFields(i2c))
        return;

    i2c.write_data[0] = static_cast<uint8_t>(ui->i2c_bit_sb->value());   // bit number
    i2c.write_length  = 1;

    uartPacketTx.payload_u.i2c = i2c;
    serialManager->sendPacket(uartPacketTx);
}

void MainWindow::on_pb_i2c_bit_set_clicked()
{
    sendI2cBitOp(true);
}

void MainWindow::on_pb_i2c_bit_clear_clicked()
{
    sendI2cBitOp(false);
}

void MainWindow::on_pb_i2c_send_clicked()
{
    sendI2cTransfer();
}

void MainWindow::on_pb_i2c_scan_clicked()
{
    memset(&uartPacketTx, 0, sizeof(uartPacketTx));
    uartPacketTx.command = CMD_I2C_SCAN;

    I2c_t i2c = {};
    i2c.speed = static_cast<uint8_t>(ui->i2c_speed_cb->currentIndex());     // scan uses speed only

    uartPacketTx.payload_u.i2c = i2c;
    serialManager->sendPacket(uartPacketTx);
}


/* ============================================================================
 *  I2C continuous send
 * ==========================================================================*/
static const int I2C_CONTINUOUS_MIN_MS = 20;    // each cycle = command + echo + result

void MainWindow::on_i2c_continuous_on_toggled(bool checked)
{
    if (!checked) {
        if (i2cContinuousTimer->isActive()) {
            i2cContinuousTimer->stop();
            appendLog("I2C continuous: stopped");
        }
        return;
    }

    bool ok = false;
    const int intervalMs = ui->i2c_continuous_le_2->text().trimmed().toInt(&ok);
    if (!ok || intervalMs < I2C_CONTINUOUS_MIN_MS) {
        appendLog(QString("I2C continuous: invalid interval - enter %1 ms or more").arg(I2C_CONTINUOUS_MIN_MS),
                  LOG_COLOR_ERROR);
        ui->i2c_continuous_on->setChecked(false);
        return;
    }
    if (!serialManager->isOpen()) {
        appendLog("I2C continuous: not connected", LOG_COLOR_ERROR);
        ui->i2c_continuous_on->setChecked(false);
        return;
    }

    // First transfer right away; don't start if the fields are invalid
    if (!sendI2cTransfer()) {
        ui->i2c_continuous_on->setChecked(false);
        return;
    }

    appendLog(QString("I2C continuous: started, every %1 ms").arg(intervalMs));
    i2cContinuousTimer->start(intervalMs);
}

void MainWindow::stopI2cContinuous(const QString &reason)
{
    i2cContinuousTimer->stop();
    appendLog("I2C continuous: stopped - " + reason, LOG_COLOR_ERROR);

    // Untick without re-entering on_i2c_continuous_on_toggled
    const QSignalBlocker blocker(ui->i2c_continuous_on);
    ui->i2c_continuous_on->setChecked(false);
}
