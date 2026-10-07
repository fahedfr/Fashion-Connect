QT += widgets network sql printsupport   # network : hachage PBKDF2 (QPasswordDigestor) ; sql + printsupport : module Clients

CONFIG += c++17

SOURCES += \
    main.cpp \
    authentification.cpp \
    employedialogs.cpp \
    login.cpp \
    appwindow.cpp \
    acceuil.cpp \
    employeswindow.cpp \
    produitswindow.cpp \
    commande.cpp \
    equipementswindow.cpp \
    fournisseurs.cpp \
    clientswindow.cpp \
    client.cpp \
    clientdialog.cpp

HEADERS += \
    authentification.h \
    employedialogs.h \
    login.h \
    appwindow.h \
    acceuil.h \
    employeswindow.h \
    produitswindow.h \
    commande.h \
    equipementswindow.h \
    fournisseurs.h \
    clientswindow.h \
    client.h \
    clientdialog.h \
    barchart.h \
    pleinecran.h

FORMS += \
    login.ui \
    acceuil.ui \
    employeswindow.ui \
    produitswindow.ui \
    commande.ui \
    equipementswindow.ui \
    fournisseurs.ui \
    clientswindow.ui \
    clientdialog.ui

RESOURCES += \
    resources.qrc

# Icône de l'application (.exe + barre des tâches sous Windows)
RC_ICONS = icones/app_icon.ico

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
