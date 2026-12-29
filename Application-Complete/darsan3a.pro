QT += widgets sql printsupport   # printsupport : catalogue, pré-facture, étiquettes de commande
QT += serialport     # Arduino : balance + capteur de couleur, lecteur RFID (QSerialPort)
QT += charts         # module Commande : statistiques (graphiques)
QT += core-private gui-private   # module Commande : export Excel (.xlsx, QZipWriter)
QT += network        # module Commande : SMS au client (API Rest JSON de Tunisie SMS)
QT += multimedia     # module Commande : son quand une commande est enregistrée (QSoundEffect)

CONFIG += c++17

# Modules compilés dans ce projet (un projet d'un seul module garde seulement les siens)
#   (Produits et Commandes sont toujours là : un devis devient une commande, une commande contient des produits)
isEmpty(MODULES_AVEC): MODULES_AVEC = ACCUEIL EMPLOYE FOURNISSEUR EQUIPEMENT CLIENT CONNEXION VISAGE AIDE INTRO PRODUIT COMMANDE
for (m, MODULES_AVEC): DEFINES += AVEC_$$m
win32: LIBS += -ldwmapi   # barres de titre claires (main.cpp)

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
    connection.cpp \
    main.cpp \
    mainwindow.cpp \
    login.cpp

HEADERS += modules.h
HEADERS += \
    connection.h \
    mainwindow.h \
    login.h

# Module Accueil : tout est dans le dossier accueil/ (la page est dans mainwindow.ui)
contains(DEFINES, AVEC_ACCUEIL) {
INCLUDEPATH += $$PWD/accueil
SOURCES += \
    accueil/accueil.cpp \
    accueil/accueilinterface.cpp
HEADERS += \
    accueil/accueil.h \
    accueil/accueilinterface.h
}

# Module Employe : tout est dans le dossier employe/ (les pages sont dans mainwindow.ui)
contains(DEFINES, AVEC_EMPLOYE) {
INCLUDEPATH += $$PWD/employe
SOURCES += \
    employe/employe.cpp \
    employe/employeinterface.cpp
HEADERS += \
    employe/employe.h \
    employe/employeinterface.h
}

# Module Produit : tout est dans le dossier produit/ (la page est dans mainwindow.ui)
#   (le devis, les ventes, la fabrication et la facture sont dans ces deux parties)
INCLUDEPATH += $$PWD/produit
SOURCES += \
    produit/produit.cpp \
    produit/produitinterface.cpp
HEADERS += \
    produit/produit.h \
    produit/produitinterface.h
#   libwebp/ : décodeur WebP de Google (BSD), car ces IA renvoient leurs photos en WebP
INCLUDEPATH += $$PWD/produit/libwebp
SOURCES += $$files($$PWD/produit/libwebp/src/dec/*.c) \
           $$files($$PWD/produit/libwebp/src/dsp/*.c) \
           $$files($$PWD/produit/libwebp/src/utils/*.c)

# Module Fournisseur : tout est dans le dossier fournisseur/ (la page est dans mainwindow.ui)
contains(DEFINES, AVEC_FOURNISSEUR) {
INCLUDEPATH += $$PWD/fournisseur
SOURCES += \
    fournisseur/fournisseur.cpp \
    fournisseur/fournisseurinterface.cpp
HEADERS += \
    fournisseur/fournisseur.h \
    fournisseur/fournisseurinterface.h
}
# carte (OpenStreetMap) : commune à Fournisseurs, Commandes et Clients -> dossier design/
SOURCES += design/designinterface.cpp
HEADERS += design/designinterface.h

# Module Equipement : tout est dans le dossier equipement/ (la page est dans mainwindow.ui)
contains(DEFINES, AVEC_EQUIPEMENT) {
INCLUDEPATH += $$PWD/equipement
SOURCES += \
    equipement/equipement.cpp \
    equipement/equipementinterface.cpp
HEADERS += \
    equipement/equipement.h \
    equipement/equipementinterface.h
}

# Module Commande : tout est dans le dossier commande/ (la page est dans mainwindow.ui)
INCLUDEPATH += $$PWD/commande
SOURCES += \
    commande/commande.cpp \
    commande/commandeinterface.cpp
HEADERS += \
    commande/commande.h \
    commande/commandeinterface.h

# Module Client : tout est dans le dossier client/ (la page est dans mainwindow.ui, aucun autre .ui)
contains(DEFINES, AVEC_CLIENT) {
INCLUDEPATH += $$PWD/client
SOURCES += \
    client/client.cpp \
    client/clientinterface.cpp
HEADERS += \
    client/client.h \
    client/clientinterface.h
}

# Module Langue : français / arabe pour toute l'application (dossier langue/)
#   fr_ar.tsv             : dictionnaire « français <TAB> arabe » (dans resources.qrc)
INCLUDEPATH += $$PWD/langue
SOURCES += langue/langue.cpp
HEADERS += langue/langue.h

# Module Aide : « Darsan3aa chat bot » (dossier aide/), bouton « Aide » de la barre du haut
#                                         apprentissage avec les notes, IA gratuite Hugging Face en dernier recours)
INCLUDEPATH += $$PWD/aide
SOURCES += \
    aide/aide.cpp \
    aide/aideinterface.cpp
HEADERS += \
    aide/aide.h \
    aide/aideinterface.h

# Module Paramètres : profil de l'utilisateur et ses réglages (dossier parametres/)
#                                                     classe Sons : effets sonores, classe ModeSombre : thème sombre)
#                                                     langue, sons, mode clair / sombre)
INCLUDEPATH += $$PWD/parametres
SOURCES += \
    parametres/parametres.cpp \
    parametres/parametresinterface.cpp
HEADERS += \
    parametres/parametres.h \
    parametres/parametresinterface.h

# Module Design : identité visuelle et animations communes (dossier design/)
INCLUDEPATH += $$PWD/design
SOURCES += design/design.cpp
HEADERS += design/design.h

# Module Intro : écran d'ouverture animé (dossier intro/, tout est dessiné en code)
#   polices : fonts/ (Playfair Display, Manrope - licence OFL, voir fonts/OFL*.txt), dans resources.qrc
INCLUDEPATH += $$PWD/intro
SOURCES += intro/intro.cpp
HEADERS += intro/intro.h

# Module Visage (Face ID) : connexion avec le visage par la webcam (dossier visage/)
#   visage/modeles/ : les 2 modèles ONNX ; opencv/ : OpenCV 4.10 compilé avec le MinGW de Qt
INCLUDEPATH += $$PWD/visage $$OUT_PWD
SOURCES += \
    visage/visage.cpp \
    visage/visageinterface.cpp
HEADERS += \
    visage/visage.h \
    visage/visageinterface.h
win32 {
    INCLUDEPATH += $$PWD/opencv/include
    LIBS += -L$$PWD/opencv/lib -lopencv_core4100 -lopencv_imgproc4100 -lopencv_dnn4100 -lopencv_objdetect4100
} else {
    INCLUDEPATH += /usr/include/opencv4
    LIBS += -lopencv_core -lopencv_imgproc -lopencv_dnn -lopencv_objdetect
}
# chemin des modèles, écrit dans un petit fichier au moment de qmake (le dossier peut contenir des espaces)
LIGNE_MODELES = "$${LITERAL_HASH}define DOSSIER_MODELES \"$$PWD/visage/modeles\""
write_file($$OUT_PWD/chemin_modeles.h, LIGNE_MODELES)
# les DLL d'OpenCV sont copiées à côté du programme après chaque compilation
win32 {
    CONFIG(debug, debug|release): DOSSIER_EXE = $$OUT_PWD/debug
    else: DOSSIER_EXE = $$OUT_PWD/release
    for (module, $$list(core imgproc dnn objdetect calib3d features2d flann)) {
        DLL = $$PWD/opencv/bin/libopencv_$${module}4100.dll
        QMAKE_POST_LINK += $$QMAKE_COPY $$shell_quote($$shell_path($$DLL)) $$shell_quote($$shell_path($$DOSSIER_EXE)) $$escape_expand(\\n\\t)
    }
}

# Un seul fichier .ui pour toute l'application
FORMS += \
    mainwindow.ui

RESOURCES += resources.qrc

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

win32: RC_ICONS = icone_app.ico

# Arduino : le code est dans les modules (dossier arduino/ : seulement les croquis .ino à téléverser)
#   balance + couleur : produit/      badges RFID : employe/      chrono de production : fournisseur/
