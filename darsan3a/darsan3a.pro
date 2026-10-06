QT += widgets

CONFIG += c++17

SOURCES += \
    main.cpp \
    login.cpp \
    appwindow.cpp \
    acceuil.cpp \
    employeswindow.cpp \
    produitswindow.cpp \
    commande.cpp

HEADERS += \
    login.h \
    appwindow.h \
    acceuil.h \
    employeswindow.h \
    produitswindow.h \
    commande.h

FORMS += \
    login.ui \
    acceuil.ui \
    employeswindow.ui \
    produitswindow.ui \
    commande.ui

RESOURCES += \
    resources.qrc

# Icône de l'application (.exe + barre des tâches sous Windows)
RC_ICONS = icones/app_icon.ico

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
