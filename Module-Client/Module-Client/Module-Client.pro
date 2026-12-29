# MODULE CLIENT - Dar el san3aa : le module seul (à ouvrir dans Qt Creator, kit Desktop Qt 6.7.3 MinGW 64-bit)
QT += widgets sql printsupport serialport charts network multimedia
QT += core-private gui-private   # export Excel (.xlsx)
CONFIG += c++17
TARGET = ModuleClient
DEFINES += AVEC_PRODUIT AVEC_COMMANDE AVEC_CLIENT
win32: LIBS += -ldwmapi
win32: RC_ICONS = icone_app.ico

# ---- MODULE CLIENT : code (client) + interface (clientinterface) ----
INCLUDEPATH += $$PWD/client
SOURCES += client/client.cpp client/clientinterface.cpp
HEADERS += client/client.h client/clientinterface.h

# ---- Ce dont il a besoin : les commandes et produits des clients, le style, la langue, le profil ----
INCLUDEPATH += $$PWD/commande $$PWD/produit $$PWD/design $$PWD/langue $$PWD/parametres
SOURCES += \
    commande/commande.cpp commande/commandeinterface.cpp \
    produit/produit.cpp produit/produitinterface.cpp \
    design/design.cpp design/designinterface.cpp \
    langue/langue.cpp \
    parametres/parametres.cpp parametres/parametresinterface.cpp
HEADERS += \
    commande/commande.h commande/commandeinterface.h \
    produit/produit.h produit/produitinterface.h \
    design/design.h design/designinterface.h \
    langue/langue.h \
    parametres/parametres.h parametres/parametresinterface.h
INCLUDEPATH += $$PWD/produit/libwebp      # décodeur d'images WebP (Google, licence BSD)
SOURCES += $$files($$PWD/produit/libwebp/src/dec/*.c) \
           $$files($$PWD/produit/libwebp/src/dsp/*.c) \
           $$files($$PWD/produit/libwebp/src/utils/*.c)

# ---- Fenêtre et base Oracle ----
SOURCES += main.cpp mainwindow.cpp connection.cpp
HEADERS += mainwindow.h connection.h modules.h
FORMS += mainwindow.ui
RESOURCES += resources.qrc
