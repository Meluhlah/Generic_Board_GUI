#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTimer>
#include "serialDefines.h"
#include "serialmanager.h"


QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    UartPacketRx_t uartPacketRx;
    UartPacketTx_t uartPacketTx;
    void gui_init();
    void refresh_ports();
    void appendLog(const QString &text, const QString &color = QString());
    bool readI2cCommonFields(I2c_t &i2c);           // address, register, speed, timeout
    bool sendI2cTransfer();                         // false if the I2C fields are invalid
    void sendI2cBitOp(bool set);                    // set (true) or clear (false) one bit
    void stopI2cContinuous(const QString &reason);

private slots:

    void on_pb_connect_clicked();

    void on_pb_rotate_ccw_pressed();

    void on_pb_rotate_cw_pressed();

    void on_pb_rotate_ccw_released();

    void on_pb_rotate_cw_released();

    void on_pb_refresh_clicked();

    void on_pb_refresh_2_clicked();

    void on_hs_speed_sliderMoved(int position);

    void on_le_dc_motor_speed_textChanged(const QString &arg1);

    void on_dial_servo_valueChanged(int value);

    void on_le_servo_pos_textChanged(const QString &arg1);

    void on_pb_set_single_led_clicked();

    void on_pb_servoParam_clicked();

    void on_pb_servoPos_clicked();

    void on_pb_solenoid_on_clicked();

    void on_pb_solenoid_off_clicked();

    void on_pb_solenoid_peakhold_clicked();

    void on_pb_set_peakHold_duty_clicked();

    void on_pb_can_send_msg_clicked();

    void on_pb_rs485_send_msg_clicked();

    void on_pb_rs232_send_msg_clicked();

    void on_pb_io2_pulse_clicked();

    void on_pb_i2c_send_clicked();

    void on_pb_i2c_scan_clicked();

    void on_pb_i2c_bit_set_clicked();

    void on_pb_i2c_bit_clear_clicked();

    void on_i2c_continuous_on_toggled(bool checked);

private:
    Ui::MainWindow *ui;
    SerialManager *serialManager;
    QTimer        *i2cContinuousTimer;
};
#endif // MAINWINDOW_H
