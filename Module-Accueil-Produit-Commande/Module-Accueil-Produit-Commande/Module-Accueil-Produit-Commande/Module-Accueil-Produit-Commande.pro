# MODULES ACCUEIL + PRODUIT + COMMANDE (un dossier par module) - Dar el san3aa : version autonome (style liquide)
# À ouvrir seul dans Qt Creator (kit Desktop Qt 6.7.3 MinGW 64-bit) ; voir LISEZMOI.txt
QT += widgets sql printsupport
QT += serialport     # Arduino : balance + capteur de couleur
QT += charts         # statistiques (graphiques)
QT += core-private gui-private   # export Excel (.xlsx)
QT += network        # e-mails, page de suivi, essayage IA
QT += multimedia     # sons

CONFIG += c++17
TARGET = ModuleAccueilProduitCommande
DEFINES += AVEC_ACCUEIL AVEC_PRODUIT AVEC_COMMANDE
win32: LIBS += -ldwmapi
win32: QMAKE_CXXFLAGS += -Wa,-mbig-obj   # un seul gros fichier .cpp : objet « big-obj »
win32: RC_ICONS = icone_app.ico

SOURCES += \
    darsan3a.cpp \
    accueil/accueil.cpp \
    produit/produit.cpp \
    commande/commande.cpp \
    commande/commandechart.cpp

HEADERS += \
    darsan3a.h \
    produit/produit.h \
    commande/commande.h \
    commande/commandechart.h \
    accueil/accueil.h \
    mainwindow.h

FORMS += \
    darsan3a.ui

RESOURCES += \
    resources_darsan3a.qrc

# un dossier par module
INCLUDEPATH += $$PWD/accueil $$PWD/commande $$PWD/produit

# libwebp/ : décodeur d'images WebP (Google, licence BSD) pour l'essayage IA
INCLUDEPATH += $$PWD/libwebp
SOURCES += $$files($$PWD/libwebp/src/dec/*.c) \
           $$files($$PWD/libwebp/src/dsp/*.c) \
           $$files($$PWD/libwebp/src/utils/*.c)
