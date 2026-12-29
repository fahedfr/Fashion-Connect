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
#   accueil.h / accueil.cpp                   : partie métier (classe Accueil : requêtes SQL du tableau de bord)
#   accueilinterface.h / accueilinterface.cpp : partie graphique (cartes, activité récente, placement plein écran)
#   notesafaire.h / notesafaire.cpp           : mur « à faire », partie métier (classe NotesAFaire : ce qu'il reste à faire)
#   murnotes.h / murnotes.cpp                 : mur « à faire », partie graphique (notes à détacher et à jeter)
#   maliste.h / maliste.cpp                   : « Ma liste à faire » après la connexion, pour tous les postes
contains(DEFINES, AVEC_ACCUEIL) {
INCLUDEPATH += $$PWD/accueil
SOURCES += \
    accueil/accueil.cpp \
    accueil/notesafaire.cpp \
    accueil/murnotes.cpp \
    accueil/maliste.cpp \
    accueil/accueilinterface.cpp
HEADERS += \
    accueil/accueil.h \
    accueil/notesafaire.h \
    accueil/murnotes.h \
    accueil/maliste.h \
    accueil/accueilinterface.h
}

# Module Employe : tout est dans le dossier employe/ (les pages sont dans mainwindow.ui)
#   employe.h / employe.cpp                   : partie métier (classe Employe : CRUD, règles, toutes les requêtes SQL)
#   employeinterface.h / employeinterface.cpp : partie graphique (classe EmployeInterface : pages, graphiques, dialogues)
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
#   produit.h / produit.cpp                   : partie métier (classe Produit, SQL, IA saison)
#   produitinterface.h / produitinterface.cpp : partie graphique (page Produits, impression)
#   (le devis, les ventes, la fabrication et la facture sont dans ces deux parties)
INCLUDEPATH += $$PWD/produit
#   essayage.h / essayage.cpp                   : partie métier de l'essayage IA (morphologie, zones, détourage)
#   essayageinterface.h / essayageinterface.cpp : partie graphique de l'essayage IA (mannequin, collection)
SOURCES += \
    produit/produit.cpp \
    produit/produitinterface.cpp \
    produit/essayage.cpp \
    produit/essayageinterface.cpp \
    produit/clientgradio.cpp
HEADERS += \
    produit/produit.h \
    produit/produitinterface.h \
    produit/essayage.h \
    produit/essayageinterface.h \
    produit/clientgradio.h
#   clientgradio.h / .cpp : appel des IA d'essayage GRATUITES (Hugging Face) pour l'essayage
#   libwebp/ : décodeur WebP de Google (BSD), car ces IA renvoient leurs photos en WebP
INCLUDEPATH += $$PWD/produit/libwebp
SOURCES += $$files($$PWD/produit/libwebp/src/dec/*.c) \
           $$files($$PWD/produit/libwebp/src/dsp/*.c) \
           $$files($$PWD/produit/libwebp/src/utils/*.c)

# Module Fournisseur : tout est dans le dossier fournisseur/ (la page est dans mainwindow.ui)
#   stock.h / stock.cpp : articles du stock et achats aux fournisseurs (partie métier, sans page Stock)
#   fournisseur.h / fournisseur.cpp                   : partie métier (classe Fournisseur, SQL)
#   fournisseurinterface.h / fournisseurinterface.cpp : partie graphique (page Fournisseurs, étoiles)
contains(DEFINES, AVEC_FOURNISSEUR) {
INCLUDEPATH += $$PWD/fournisseur
SOURCES += \
    fournisseur/fournisseur.cpp \
    fournisseur/fournisseurinterface.cpp \
    fournisseur/stock.cpp
HEADERS += \
    fournisseur/fournisseur.h \
    fournisseur/fournisseurinterface.h \
    fournisseur/stock.h
}
# carte (OpenStreetMap) : commune à Fournisseurs, Commandes et Clients -> dossier design/
SOURCES += design/cartegps.cpp
HEADERS += design/cartegps.h

# Module Equipement : tout est dans le dossier equipement/ (la page est dans mainwindow.ui)
#   equipement.h / equipement.cpp                   : partie métier (classes Equipement, Cadenas, Piece, Modele, Planning)
#   equipementinterface.h / equipementinterface.cpp : partie graphique (page Équipements, dessins, fenêtres)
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
    commande/listescommandes.cpp \
    commande/commandechart.cpp \
    commande/recuanime.cpp \
    commande/pagepaiement.cpp
HEADERS += \
    commande/commande.h \
    commande/listescommandes.h \
    commande/commandechart.h \
    commande/recuanime.h \
    commande/pagepaiement.h

# Module Client : tout est dans le dossier client/ (la page est dans mainwindow.ui, aucun autre .ui)
contains(DEFINES, AVEC_CLIENT) {
INCLUDEPATH += $$PWD/client
SOURCES += \
    client/client.cpp \
    client/moduleclient.cpp \
    client/clientcarte.cpp \
    client/metiersclientinterface.cpp \
    client/suiviclient.cpp \
    client/suiviclientinterface.cpp \
    client/ficheclient.cpp \
    client/impressionclient.cpp \
    client/clientgraphique.cpp
HEADERS += \
    client/client.h \
    client/suiviclient.h \
    client/clientgraphique.h
}

# Module Langue : français / arabe pour toute l'application (dossier langue/)
#   langue.h / langue.cpp : traduction à l'affichage (libellés, boutons, tableaux, listes, PDF...)
#   fr_ar.tsv             : dictionnaire « français <TAB> arabe » (dans resources.qrc)
INCLUDEPATH += $$PWD/langue
SOURCES += \
    langue/langue.cpp
HEADERS += \
    langue/langue.h

# Module Aide : « Darsan3aa chat bot » (dossier aide/), bouton « Aide » de la barre du haut
#   aide.h / aide.cpp                   : partie métier (base de connaissances FR / AR, chiffres en direct,
#                                         apprentissage avec les notes, IA gratuite Hugging Face en dernier recours)
#   aideinterface.h / aideinterface.cpp : partie graphique (panneau à droite, effet de frappe, étoiles)
INCLUDEPATH += $$PWD/aide
SOURCES += \
    aide/aide.cpp \
    aide/aideinterface.cpp
HEADERS += \
    aide/aide.h \
    aide/aideinterface.h

# Module Paramètres : profil de l'utilisateur et ses réglages (dossier parametres/)
#   parametres.h / parametres.cpp                   : partie métier (réglages par utilisateur dans QSettings,
#                                                     classe Sons : effets sonores, classe ModeSombre : thème sombre)
#   parametresinterface.h / parametresinterface.cpp : partie graphique (fenêtre « Mon profil » : photo, informations,
#                                                     langue, sons, mode clair / sombre)
INCLUDEPATH += $$PWD/parametres
SOURCES += \
    parametres/droits.cpp \
    parametres/parametres.cpp \
    parametres/parametresinterface.cpp
HEADERS += \
    parametres/droits.h \
    parametres/parametres.h \
    parametres/parametresinterface.h

# Module Design : identité visuelle et animations communes (dossier design/)
#   design.h / design.cpp         : palette, polices, icônes au trait, cartes des métiers, vagues
#   animations.h / animations.cpp : bandeau des métiers, sidebar animée, transitions, rideau de connexion
#   gabarit.h / gabarit.cpp       : même place et même style des boutons, filtres et recherche dans tous les modules
#   pdfmaison.h / pdfmaison.cpp   : même en-tête (comme le catalogue des produits) dans tous les PDF
INCLUDEPATH += $$PWD/design
SOURCES += \
    design/design.cpp \
    design/navhaut.cpp \
    design/boutonplus.cpp \
    design/rechercheelastique.cpp \
    design/confirmation.cpp \
    design/palettecommandes.cpp \
    design/animations.cpp \
    design/fenetres.cpp \
    design/cadre.cpp \
    design/gabarit.cpp \
    design/pdfmaison.cpp \
    design/tableauimprimable.cpp \
    design/documentsections.cpp \
    design/excelmaison.cpp \
    design/calendriersemaine.cpp \
    design/dialogue.cpp
HEADERS += \
    design/design.h \
    design/navhaut.h \
    design/boutonplus.h \
    design/rechercheelastique.h \
    design/confirmation.h \
    design/palettecommandes.h \
    design/animations.h \
    design/fenetres.h \
    design/cadre.h \
    design/gabarit.h \
    design/pdfmaison.h \
    design/tableauimprimable.h \
    design/documentsections.h \
    design/survolanneau.h \
    design/identifiant.h \
    design/excelmaison.h \
    design/calendriersemaine.h \
    design/dialogue.h

# Module Intro : écran d'ouverture animé (dossier intro/, tout est dessiné en code)
#   intro.h / intro.cpp : fils, aiguille, logo, slogan, cartes flottantes, vagues (même style que le site)
#   polices : fonts/ (Playfair Display, Manrope - licence OFL, voir fonts/OFL*.txt), dans resources.qrc
INCLUDEPATH += $$PWD/intro
SOURCES += \
    intro/intro.cpp
HEADERS += \
    intro/intro.h

# Module Visage (Face ID) : connexion avec le visage par la webcam (dossier visage/)
#   visage.h / visage.cpp                   : partie métier (empreintes dans EMPLOYE.VISAGE, OpenCV YuNet + SFace)
#   visageinterface.h / visageinterface.cpp : partie graphique (fenêtre de la caméra animée)
#   visage/modeles/ : les 2 modèles ONNX ; opencv/ : OpenCV 4.10 compilé avec le MinGW de Qt
INCLUDEPATH += $$PWD/visage $$OUT_PWD
SOURCES += visage/visage.cpp visage/visageinterface.cpp
HEADERS += visage/visage.h visage/visageinterface.h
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

RESOURCES += \
    resources.qrc

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

# Logo Dar el san3aa : icône du programme .exe (Windows) ; icône des fenêtres dans main.cpp (icons/icone_app.png)
win32: RC_ICONS = icone_app.ico

# Arduino (dossier arduino/) : entrée en stock (balance + couleur) et pointage RFID (RC522 + LCD)
#   entreestock.h / .cpp, pointagerfid.h / .cpp : partie métier (QSerialPort, SQL)
#   entreestockinterface.cpp, pointagerfidinterface.cpp : partie graphique (boutons, fenêtres, notifications)
INCLUDEPATH += $$PWD/arduino
SOURCES += \
    arduino/entreestock.cpp \
    arduino/entreestockinterface.cpp
HEADERS += \
    arduino/entreestock.h \
    arduino/fenetrearduino.h
contains(DEFINES, AVEC_FOURNISSEUR) {   # chrono de production (page Fournisseurs)
    SOURCES += arduino/arduino.cpp arduino/chronointerface.cpp
    HEADERS += arduino/arduino.h
}
contains(DEFINES, AVEC_EMPLOYE) {       # pointage RFID (page Employés)
    SOURCES += arduino/pointagerfid.cpp arduino/pointagerfidinterface.cpp
    HEADERS += arduino/pointagerfid.h
}
