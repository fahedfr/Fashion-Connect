QT += core gui widgets sql printsupport

CONFIG += c++17 console

# Projet autonome du module Client (ouvrir CE fichier .pro dans Qt Creator)
include(client.pri)

SOURCES += main.cpp

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
