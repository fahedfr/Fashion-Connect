#ifndef ARDUINO_H
#define ARDUINO_H

#include <QByteArray>
#include <QString>
#include <QtSerialPort/QSerialPort>
#include <QtSerialPort/QSerialPortInfo>

class Arduino
{
public:
    Arduino();
    ~Arduino();

    int connect_arduino();                    // connects PC to Arduino (0 = ok, 1 = open error, -1 = not found)
    int close_arduino();                      // closes the serial connection
    void write_to_arduino(const QByteArray &d); // sends data to Arduino
    QByteArray read_from_arduino();           // reads available bytes from Arduino
    QSerialPort *getserial();                 // accessor for QObject::connect(readyRead...)
    QString getarduino_port_name() const;

private:
    QSerialPort *serial;
    static const quint16 arduino_uno_vendor_id = 9025;   // 0x2341 (Arduino Uno)
    static const quint16 arduino_uno_product_id = 67;    // 0x0043 (Arduino Uno)
    QString arduino_port_name;
    bool arduino_is_available;
    QByteArray data;
};

#endif // ARDUINO_H