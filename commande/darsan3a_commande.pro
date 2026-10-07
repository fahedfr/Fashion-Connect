QT += widgets

CONFIG += c++17

SOURCES += \
    main.cpp \
    commande.cpp

HEADERS += \
    commande.h \
    pleinecran.h

FORMS += \
    commande.ui

RESOURCES += \
    resources.qrc

# Icône de l'application (.exe + barre des tâches sous Windows)
RC_ICONS = icones/app_icon.ico
