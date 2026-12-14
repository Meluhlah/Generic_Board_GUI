#ifndef SERIALMANAGER_H
#define SERIALMANAGER_H

#include <QObject>
#include <QSerialPort>
#include <QSerialPortInfo>
#include "serialDefines.h"
#include <QDebug>

class SerialManager : public QObject
{
    Q_OBJECT
public:
    explicit SerialManager(QObject *parent = nullptr);
    bool openPort(QString portName, int baudRate);
    QStringList get_com_ports();
    void sendPacket(UartPacketTx_t &packet);
    void calc_checksum(UartPacketTx_t &packet);
    void closePort();
    bool isOpen() const { return serialPort && serialPort->isOpen(); }

    static QString commandName(UartCommands_e cmd);
    static QString describePacket(const UartPacketTx_t &packet, const QString &prefix = "TX  ");
    static QString describeResponse(const UartPacketRx_t &packet);
    static uint32_t calcRxChecksum(const UartPacketRx_t &packet);
    static QString hexBytes(const uint8_t *data, int len);

signals:
    void packetSent(const QString &description);    // emitted after a packet is written
    void logMessage(const QString &message);         // errors / info for the comms window
    void packetReceived(const QString &description); // emitted for every valid board -> PC packet

private slots:
    void onReadyRead();

private:
    QSerialPort *serialPort;
    QByteArray   rxBuffer;
    bool         rxResyncing = false;

};

#endif // SERIALMANAGER_H
