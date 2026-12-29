#include "arduino.h"
#include <QSerialPortInfo>
#include <QDebug>

// Constructor: runs when we create an Arduino object
Arduino::Arduino()
{
    serial = new QSerialPort;
    arduino_port_name = "";
    arduino_is_available = false;
    data = "";
}

// Destructor: runs when the object is destroyed
Arduino::~Arduino()
{
    close_arduino();
    delete serial;
}

// Returns: 0 = connected, 1 = port found but cannot be opened, -1 = no Arduino found
int Arduino::connect_arduino()
{
    arduino_is_available = false;
    arduino_port_name = "";

    const auto ports = QSerialPortInfo::availablePorts();

    // Try 1: exact VID/PID of an original Arduino Uno
    for (const QSerialPortInfo &info : ports) {
        if (info.hasVendorIdentifier() && info.hasProductIdentifier()
            && info.vendorIdentifier() == arduino_uno_vendor_id
            && info.productIdentifier() == arduino_uno_product_id) {
            arduino_is_available = true;
            arduino_port_name = info.portName();
            break;
        }
    }

    // Try 2: look at the name/description (clones: CH340, FTDI, USB Serial)
    if (!arduino_is_available) {
        for (const QSerialPortInfo &info : ports) {
            const QString txt = (info.description() + " " + info.manufacturer()).toLower();
            if (txt.contains("arduino") || txt.contains("ch340")
                || txt.contains("usb serial") || txt.contains("ftdi")) {
                arduino_is_available = true;
                arduino_port_name = info.portName();
                break;
            }
        }
    }

    // Try 3: only one serial port on the PC, so it must be the Arduino
    if (!arduino_is_available && ports.size() == 1) {
        arduino_is_available = true;
        arduino_port_name = ports.first().portName();
    }

    if (!arduino_is_available)
        return -1;

    if (serial->isOpen())
        serial->close();

    serial->setPortName(arduino_port_name);
    if (!serial->open(QSerialPort::ReadWrite)) {
        qDebug() << "Arduino open error:" << serial->errorString();
        return 1;
    }
    serial->setBaudRate(QSerialPort::Baud9600);
    serial->setDataBits(QSerialPort::Data8);
    serial->setParity(QSerialPort::NoParity);
    serial->setStopBits(QSerialPort::OneStop);
    serial->setFlowControl(QSerialPort::NoFlowControl);
    return 0;
}

// Returns: 0 = closed, 1 = was not open
int Arduino::close_arduino()
{
    if (serial && serial->isOpen()) {
        serial->close();
        return 0;
    }
    return 1;
}

// Sends bytes to the Arduino
void Arduino::write_to_arduino(const QByteArray &d)
{
    if (serial && serial->isWritable())
        serial->write(d);
    else
        qDebug() << "Cannot write: serial not writable";
}

// Reads whatever bytes the Arduino sent
QByteArray Arduino::read_from_arduino()
{
    if (serial && serial->isReadable()) {
        data = serial->readAll();
        return data;
    }
    return QByteArray();
}

// Gives access to the QSerialPort (needed for connect(... readyRead ...))
QSerialPort *Arduino::getserial()
{
    return serial;
}

// Gives the port name, for example "COM3"
QString Arduino::getarduino_port_name() const
{
    return arduino_port_name;
}