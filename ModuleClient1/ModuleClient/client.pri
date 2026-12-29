# Module Client - a inclure dans le .pro principal avec :  include(ModuleClient/client.pri)
QT += sql printsupport

INCLUDEPATH += $$PWD/h

HEADERS += \
    $$PWD/h/client.h \
    $$PWD/h/clientdialog.h \
    $$PWD/h/clientswindow.h \
    $$PWD/h/barchart.h \
    $$PWD/h/connection.h

SOURCES += \
    $$PWD/cpp/client.cpp \
    $$PWD/cpp/clientdialog.cpp \
    $$PWD/cpp/clientswindow.cpp \
    $$PWD/cpp/connection.cpp

FORMS += \
    $$PWD/ui/clientdialog.ui \
    $$PWD/ui/clientswindow.ui

RESOURCES += \
    $$PWD/resources_client.qrc
