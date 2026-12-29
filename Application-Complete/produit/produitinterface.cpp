#include "produitinterface.h"
#include <QScrollBar>
#include "parametres.h"
#include "designinterface.h"
#include "design.h"
#include "mainwindow.h"
#include "langue.h"
#include "ui_mainwindow.h"
#include "produit.h"
#include <QMap>
#include <QListWidget>
#include <QTime>
#include <QCryptographicHash>
#include <QStandardPaths>
#include <QGuiApplication>
#include <QScreen>
#include <climits>
#include <memory>
#include <algorithm>
#include <QApplication>
#include <QButtonGroup>
#include <QColor>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QEvent>
#include <QSpinBox>
#include <QSqlQuery>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QAbstractButton>
#include <QTimer>
#include <QStyle>
#include <QSignalBlocker>
#include <QToolButton>
#include <QTableWidget>
#include <QLocale>
#include <QPageSize>
#include <QPdfWriter>
#include <QProgressBar>
#include <functional>
#include <QDesktopServices>
#include <QDir>
#include <QPrintDialog>
#include <QPrinter>
#include <QRadioButton>
#include <QUrl>
#include <QCheckBox>
#include <QFont>
#include <QImage>
#include <QLinearGradient>
#include <QPageLayout>
#include <QFileInfo>
#include <QAbstractSpinBox>
#include <QMouseEvent>
#include <QToolTip>
#include <QtMath>
#include <QHash>
#include <QStyleFactory>
#include <QCoreApplication>
#include <QMenu>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <cmath>
#include <QDateTime>
#include <QKeyEvent>
#include <QRandomGenerator>
#include <QStackedWidget>
#include <QVariantAnimation>
#ifdef AVEC_COMMANDE
#include "commande.h"
#endif

//  MODULE PRODUIT - partie GRAPHIQUE (interface)
//    1. outils de l'interface : couleurs, saisons, images, listes déroulantes
//    2. dessin et impression : catalogue, facture pro forma (DocumentImprimable)
//    3. éléments communs des pages : bandeau, cartes, champs, barre du bas, page d'impression
//    3b. couleurs disponibles : vignettes recolorées par l'IA, fenêtre « Ajouter une couleur »
//    4. page Produits (méthodes de MainWindow) : cartes, filtres, formulaire (stock par couleur), détail,
//       tendances, impression, facture pro forma, demande de production, passer une commande
//  La page est dessinée dans mainwindow.ui (pageProduits) : aucun autre fichier .ui.
//  La couche métier (requêtes Oracle, IA saison, tendances, stock par couleur, pro forma) est la
//  classe Produit (produit/produit.cpp).
//  Dans mainwindow.cpp il n'y a que les appels : initialiserModuleProduits(),
//  afficherProduits() dans la navigation et placerElementsProduits() au redimensionnement.

namespace ProduitInterface {

// OUTILS DU MODULE PRODUIT

// Lit un code couleur tapé par l'utilisateur ("#13878A" ou "1A8F8A") ; invalide si incorrect
QColor lireCouleur(QString texte)
{
    texte = texte.trimmed().remove(' ');
    if (!texte.startsWith('#'))
        texte.prepend('#');
    // on accepte seulement #RGB ou #RRGGBB (chiffres hexadécimaux)
    static const QRegularExpression format("^#([0-9A-Fa-f]{3}|[0-9A-Fa-f]{6})$");
    if (!format.match(texte).hasMatch())
        return QColor();
    return QColor(texte);
}

// Reconnaît le nom d'une couleur à partir de sa teinte (cercle chromatique) et de sa luminosité.
// Ex : #152 (vert très sombre) -> "Vert foncé", #B4432F -> "Rose", #8C918A -> "Gris"
QString nomProche(const QColor &c)
{
    const int h = c.hsvHue();          // 0..359 (-1 si gris)
    const int sat = c.hsvSaturation(); // 0..255
    const int val = c.value();         // 0..255 (luminosité)

    // Couleurs sans teinte : noir, gris, blanc
    if (val < 40)
        return "Noir";
    if (sat < 35 || h < 0) {
        if (val > 225)
            return "Blanc";
        return val < 90 ? "Gris foncé" : (val > 180 ? "Gris clair" : "Gris");
    }

    QString nom;
    if (h < 15 || h >= 335) {
        if (sat < 130 && val > 190)
            return "Rose";
        nom = val < 150 ? "Bordeaux" : "Rouge";
    } else if (h >= 20 && h < 55 && sat < 120 && val > 150)
        return "Beige";
    else if (h < 40)
        nom = val < 150 ? "Marron" : "Orange";
    else if (h < 70)
        nom = "Jaune";
    else if (h < 165)
        nom = "Vert";
    else if (h < 195)
        nom = "Turquoise";
    else if (h < 255)
        nom = val < 110 ? "Bleu marine" : "Bleu";
    else if (h < 290)
        nom = "Violet";
    else
        nom = "Rose";

    if (nom == "Marron" || nom == "Bleu marine" || nom == "Bordeaux")
        return nom;
    if (val < 110)
        return nom + " foncé";
    if (sat < 110 && val > 200)
        return nom + " clair";
    return nom;
}

QString codeCouleur(const QString &nom)
{
    return Produit::codeCouleur(nom);
}

// IMAGE peut contenir un chemin complet ou juste un nom de fichier des ressources ("tile_robe.png")
QString cheminImage(const QString &image)
{
    if (image.isEmpty() || QFile::exists(image))
        return image;
    const QString ressource = ":/icons/" + image;
    return QFile::exists(ressource) ? ressource : image;
}

// ---------- Article sans fond ----------
// Le masque vient de l'IA de recoloration (Produit::preparerPhoto) : 1 = article, 0 = fond.
// On ne retire le fond que si le masque est fiable (l'article ne touche pas tous les bords, ni trop petit
// ni toute la photo) ; sinon on garde la photo telle quelle, posée en petit sur le fond uni.
QImage sansFond(const PhotoIa &ia, const QImage &img)
{
    const int w = ia.image.width(), h = ia.image.height();
    if (!ia.estValide() || img.size() != ia.image.size() || ia.masque.size() != w * h)
        return img;
    double total = 0, bord = 0;
    int nBord = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float m = ia.masque[y * w + x];
            total += m;
            if (x == 0 || y == 0 || x == w - 1 || y == h - 1) {
                bord += m;
                ++nBord;
            }
        }
    const double part = total / (w * h);
    if (part < 0.03 || part > 0.92 || (nBord && bord / nBord > 0.45))
        return img;
    QImage res = img.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < h; ++y) {
        QRgb *ligne = reinterpret_cast<QRgb *>(res.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const float m = qBound(0.0f, (ia.masque[y * w + x] - 0.15f) / 0.7f, 1.0f);
            ligne[x] = qRgba(qRed(ligne[x]), qGreen(ligne[x]), qBlue(ligne[x]), qRound(qAlpha(ligne[x]) * m));
        }
    }
    return res;
}

// partie non transparente de l'image + une petite marge
QImage recadrerSurArticle(const QImage &img)
{
    if (!img.hasAlphaChannel())
        return img;
    int x0 = img.width(), y0 = img.height(), x1 = -1, y1 = -1;
    for (int y = 0; y < img.height(); ++y) {
        const QRgb *ligne = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x)
            if (qAlpha(ligne[x]) > 24) {
                x0 = qMin(x0, x); x1 = qMax(x1, x);
                y0 = qMin(y0, y); y1 = qMax(y1, y);
            }
    }
    if (x1 < x0 || y1 < y0)
        return img;
    const int m = qMax(x1 - x0, y1 - y0) / 30;
    return img.copy(QRect(QPoint(x0 - m, y0 - m), QPoint(x1 + m, y1 + m)).intersected(img.rect()));
}

// Photo sans fond, recadrée sur l'article. Faite une seule fois par photo : gardée en mémoire et dans le
// dossier cache de l'appli (le calcul n'est pas refait à chaque affichage ni au prochain lancement).
QImage articleDetoure(const QString &image)
{
    const QString chemin = cheminImage(image);
    if (chemin.isEmpty())
        return QImage();
    const QFileInfo info(chemin);
    const QString cle = chemin + "|" + QString::number(info.lastModified().toMSecsSinceEpoch()) + "|"
                        + QString::number(info.size());
    static QHash<QString, QImage> memoire;
    if (memoire.contains(cle))
        return memoire.value(cle);

    const QString dossier = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/articles_sans_fond";
    const QString fichier = dossier + "/"
                            + QString::fromLatin1(QCryptographicHash::hash(cle.toUtf8(), QCryptographicHash::Md5).toHex())
                            + ".png";
    QImage res(fichier);
    if (res.isNull()) {
        const QImage photo(chemin);
        if (photo.isNull())
            return QImage();
        if (photo.hasAlphaChannel()) {   // photo déjà détourée (PNG transparent) : gardée telle quelle
            res = recadrerSurArticle(photo.convertToFormat(QImage::Format_ARGB32));
        } else {
            const PhotoIa ia = Produit::preparerPhoto(photo, 640);
            res = recadrerSurArticle(sansFond(ia, ia.estValide() ? ia.image : photo));
        }
        if (res.isNull())
            res = photo;
        QDir().mkpath(dossier);
        res.save(fichier, "PNG");
    }
    if (memoire.size() > 300)
        memoire.clear();
    memoire.insert(cle, res);
    return res;
}

// Article centré dans la zone, en entier (jamais coupé), à « part » de la zone
void dessinerArticle(QPainter &p, const QRectF &zone, const QImage &article, double part)
{
    if (article.isNull())
        return;
    const QSizeF t = QSizeF(article.size()).scaled(zone.size() * part, Qt::KeepAspectRatio);
    // réduction faite d'abord avec une vraie moyenne des pixels : dessinée directement en tout petit,
    // la photo perdait ses couleurs (rayures en moiré, tissu clair délavé)
    const qreal r = p.device() ? p.device()->devicePixelRatioF() : 1.0;
    const QSize cible = (t * r).toSize();
    const QImage petite = cible.isValid() && cible.width() < article.width()
                              ? article.scaled(cible, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                              : article;
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(QRectF(zone.center().x() - t.width() / 2, zone.center().y() - t.height() / 2, t.width(), t.height()),
                petite, QRectF(petite.rect()));
    p.restore();
}

// Vignette d'une carte (l x h, coins du haut arrondis) : fond uni + article sans fond, en petit et centré
QPixmap vignette(const QString &chemin, int l, int h)
{
    const QImage article = articleDetoure(chemin);
    if (article.isNull())
        return QPixmap();
    const qreal r = qApp->devicePixelRatio();
    QPixmap res(qRound(l * r), qRound(h * r));
    res.setDevicePixelRatio(r);
    res.fill(Qt::transparent);
    QPainter p(&res);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath forme;
    forme.addRoundedRect(0, 0, l, h + 12, 11, 11);   // dépasse en bas : seuls les coins du haut sont ronds
    p.setClipPath(forme);
    p.fillRect(QRectF(0, 0, l, h), FOND_PHOTO);
    dessinerArticle(p, QRectF(0, 0, l, h), article, 0.84);
    return res;
}

// Texte sans accents et en minuscules : "Été" -> "ete" (la recherche ignore les accents)
QString sansAccents(const QString &texte)
{
    QString r;
    for (const QChar ch : texte.normalized(QString::NormalizationForm_D))
        if (ch.category() != QChar::Mark_NonSpacing)
            r += ch;
    return r.toLower();
}

// Sélectionne une valeur dans une liste "avec + Nouveau…" (l'ajoute si elle n'y est pas encore)
void choisirDansListe(QComboBox *liste, const QString &valeur)
{
    if (valeur.isEmpty())
        return;
    int i = liste->findText(valeur, Qt::MatchFixedString);
    if (i < 0) {
        liste->insertItem(liste->count() - 1, valeur);   // juste avant "+ Nouveau…"
        i = liste->count() - 2;
    }
    liste->setCurrentIndex(i);
    liste->setProperty("dernier", i);
}

// Liste déroulante : valeurs de base + valeurs déjà enregistrées dans Oracle + "+ Nouvelle …" en dernier.
// La nouvelle valeur est enregistrée dans la base avec le produit, puis revient toute seule dans la liste.
void preparerListe(QComboBox *liste, QStringList valeurs, const QStringList &deLaBase,
                   const QString &quoi, QWidget *page)
{
    for (const QString &v : deLaBase)
        if (!valeurs.contains(v, Qt::CaseInsensitive))
            valeurs << v;
    liste->addItems(valeurs);
    liste->addItem("+  Nouvelle " + quoi + "…");
    liste->setProperty("dernier", 0);   // pour revenir en arrière si on annule

    QObject::connect(liste, &QComboBox::activated, page, [=](int i) {
        if (i != liste->count() - 1) {
            liste->setProperty("dernier", i);
            return;
        }
        const int avant = liste->property("dernier").toInt();
        bool ok = false;
        const QString nouvelle = QInputDialog::getText(page, "Nouvelle " + quoi, "Nom de la " + quoi + " :",
                                                       QLineEdit::Normal, QString(), &ok).trimmed();
        if (!ok || nouvelle.isEmpty()) {
            liste->setCurrentIndex(avant);
            return;
        }
        if (nouvelle.size() > 50) {   // CATEGORIE et MATIERE : VARCHAR2(50)
            Fenetre::warning(page, "Nouvelle " + quoi, "50 caractères maximum.");
            liste->setCurrentIndex(avant);
            return;
        }
        choisirDansListe(liste, nouvelle);
    });
}

//  DESSIN ET IMPRESSION (catalogue, facture pro forma)
//  Chaque document dessine ses pages dans un repère fixe LARGEUR x HAUTEUR (feuille A4 à 150 ppp).
//  La classe DocumentImprimable s'occupe des sorties : aperçu, PDF, PNG et imprimante.
//  Les calculs (prix, totaux, TVA, saison) viennent de la classe Produit.

namespace dessin {

QFont police(int taillePx, bool gras)
{
    QFont f("Segoe UI");
    f.setPixelSize(taillePx);
    f.setBold(gras);
    return f;
}

// Texte coupé avec "…" s'il est trop long pour la largeur
QString couper(const QPainter &p, const QString &t, qreal largeur)
{
    return p.fontMetrics().elidedText(t, Qt::ElideRight, int(largeur));
}

QString dt(double v)
{
    return QLocale(QLocale::French).toString(double(v), 'f', 3) + " DT";
}

QColor fondSaison(const QString &)
{
    return FOND_PHOTO;   // même fond pour toutes les saisons (la saison est dans le badge)
}

QColor couleurSaison(const QString &code)
{
    for (const Saison &sa : SAISONS)
        if (sa.code == code)
            return QColor(sa.couleur);
    return GRIS;
}

// Image du produit (chemin complet ou fichier des ressources), recadrée pour remplir le rectangle.
// Sans image : le cintre gris-bleu au centre.
void dessinerPhoto(QPainter &p, const QRectF &zone, const QString &image)
{
    const QImage article = articleDetoure(image);
    if (!article.isNull()) {   // article sans fond, en entier et centré (le fond uni est déjà dessiné)
        dessinerArticle(p, zone, article, 0.86);
        return;
    }
    QPixmap cintre(":/icons/placeholder.png");
    if (!cintre.isNull()) {
        const QSizeF t = QSizeF(cintre.size()).scaled(QSizeF(zone.width() * 0.45, zone.height() * 0.45), Qt::KeepAspectRatio);
        p.drawPixmap(QRectF(zone.center().x() - t.width() / 2, zone.center().y() - t.height() / 2,
                            t.width(), t.height()), cintre, QRectF(cintre.rect()));
    }
}

} // namespace dessin

// ---------- Classe de base : un document imprimable ----------

QImage DocumentImprimable::imagePage(int page, double echelle) const
{
    QImage img(qRound(LARGEUR * echelle), qRound(HAUTEUR * echelle), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::white);
    QPainter p(&img);
    p.scale(echelle, echelle);
    dessinerPage(p, page);
    p.end();
    return img;
}

bool DocumentImprimable::exporterPdf(const QString &fichier, int copies, QString *erreur) const
{
    QPdfWriter pdf(fichier);
    pdf.setTitle(titreDocument());
    pdf.setCreator("Dar el san3aa");
    pdf.setResolution(150);
    pdf.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait, QMarginsF(0, 0, 0, 0)));
    QPainter p;
    if (!p.begin(&pdf)) {
        *erreur = "Impossible de créer le fichier PDF (est-il ouvert dans un autre programme ?).";
        return false;
    }
    dessinerToutesLesPages(p, copies, [&pdf]() { return pdf.newPage(); });
    p.end();
    return true;
}

// Un fichier PNG par page et par exemplaire : catalogue.png, ou catalogue_copie1_page2.png, ...
QStringList DocumentImprimable::exporterPng(const QString &fichier, int copies, QString *erreur) const
{
    QStringList crees;
    const QFileInfo info(fichier);
    const QString base = info.path() + "/" + info.completeBaseName();
    const int pages = nombrePages();
    for (int c = 1; c <= copies; ++c)
        for (int i = 0; i < pages; ++i) {
            QString nom = base;
            if (copies > 1)
                nom += QString("_copie%1").arg(c);
            if (pages > 1)
                nom += QString("_page%1").arg(i + 1);
            nom += ".png";
            if (!imagePage(i, 2.0).save(nom, "PNG")) {   // 2480 x 3508 px = A4 à 300 ppp
                *erreur = "Impossible d'enregistrer " + nom;
                return crees;
            }
            crees << nom;
        }
    return crees;
}

bool DocumentImprimable::imprimer(QPrinter &imprimante, int copies, QString *erreur) const
{
    imprimante.setFullPage(true);
    int boucles = copies;   // si le pilote ne sait pas faire les copies, on dessine les pages plusieurs fois
    if (imprimante.supportsMultipleCopies()) {
        imprimante.setCopyCount(copies);
        boucles = 1;
    }
    QPainter p;
    if (!p.begin(&imprimante)) {
        *erreur = "Impossible de démarrer l'impression.";
        return false;
    }
    dessinerToutesLesPages(p, boucles, [&imprimante]() { return imprimante.newPage(); });
    p.end();
    return true;
}

// Place notre repère LARGEUR x HAUTEUR sur le support (PDF, imprimante) et dessine "copies" fois
void DocumentImprimable::dessinerToutesLesPages(QPainter &p, int copies,
                                                const std::function<bool()> &nouvellePage) const
{
    const QRect support = p.viewport();
    const double e = qMin(support.width() / double(LARGEUR), support.height() / double(HAUTEUR));
    bool premiere = true;
    for (int c = 0; c < copies; ++c)
        for (int i = 0; i < nombrePages(); ++i) {
            if (!premiere && !nouvellePage())
                return;
            premiere = false;
            p.save();
            p.translate((support.width() - LARGEUR * e) / 2, (support.height() - HAUTEUR * e) / 2);
            p.scale(e, e);
            dessinerPage(p, i);
            p.restore();
        }
}

// ---------- Catalogue : 9 paquets par page A4 (3 x 3) ----------

CatalogueImprimable::CatalogueImprimable(const QList<Produit> &produits, const QString &titre)
    : m_produits(produits), m_titre(titre.isEmpty() ? QString("Catalogue des produits") : titre)
{
    for (const auto &f : Produit::listerFournisseurs())
        m_fournisseurs[f.first] = f.second;
}

void CatalogueImprimable::dessinerPage(QPainter &p, int page) const
{
    using namespace dessin;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.fillRect(QRect(0, 0, LARGEUR, HAUTEUR), Qt::white);   // PDF : toujours sur fond blanc

    // En-tête : bandeau turquoise, logo, titre
    QLinearGradient degrade(0, 0, LARGEUR, 0);
    degrade.setColorAt(0, TEAL);
    degrade.setColorAt(1, TEAL_CLAIR);
    p.fillRect(QRect(0, 0, LARGEUR, 220), degrade);
    p.fillRect(QRect(0, 220, LARGEUR, 8), ORANGE);
    QPixmap logo(":/icons/logo_blanc.png");
    if (!logo.isNull())
        p.drawPixmap(QRectF(56, 22, 226, 176), logo, QRectF(logo.rect()));
    p.setPen(Qt::white);
    p.setFont(police(54, true));
    Langue::drawText(p, QRectF(320, 40, LARGEUR - 380, 70), Qt::AlignLeft | Qt::AlignVCenter, m_titre);
    p.setFont(police(22));
    Langue::drawText(p, QRectF(320, 112, LARGEUR - 380, 34), Qt::AlignLeft | Qt::AlignVCenter,
               "Dar el san3aa  ·  Atelier de confection — vente en paquets XS → XXL");
    p.setFont(police(19));
    p.setPen(QColor(255, 255, 255, 215));
    Langue::drawText(p, QRectF(320, 150, LARGEUR - 380, 30), Qt::AlignLeft | Qt::AlignVCenter,
               QString("Édité le %1   ·   %2 paquet(s)   ·   prix en dinars tunisiens (DT)")
                   .arg(QDate::currentDate().toString("dd/MM/yyyy")).arg(m_produits.size()));

    // Grille de 3 x 3 cartes
    const qreal marge = 60, ecart = 28, haut = 270, bas = HAUTEUR - 110;
    const qreal lCarte = (LARGEUR - 2 * marge - 2 * ecart) / 3.0;
    const qreal hCarte = (bas - haut - 2 * ecart) / 3.0;
    const int debut = page * PAR_PAGE;
    for (int i = 0; i < PAR_PAGE && debut + i < m_produits.size(); ++i)
        dessinerCarte(p, QRectF(marge + (i % 3) * (lCarte + ecart), haut + (i / 3) * (hCarte + ecart), lCarte, hCarte),
                      m_produits[debut + i]);
    if (m_produits.isEmpty()) {
        p.setPen(GRIS);
        p.setFont(police(26));
        Langue::drawText(p, QRectF(0, haut, LARGEUR, 200), Qt::AlignCenter, "Aucun paquet à afficher.");
    }

    // Pied de page
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(marge, HAUTEUR - 80), QPointF(LARGEUR - marge, HAUTEUR - 80));
    p.setFont(police(18));
    p.setPen(GRIS);
    Langue::drawText(p, QRectF(marge, HAUTEUR - 74, 700, 50), Qt::AlignLeft | Qt::AlignVCenter,
               "Dar el san3aa — Connecter • Produire • Réussir");
    Langue::drawText(p, QRectF(LARGEUR - marge - 300, HAUTEUR - 74, 300, 50), Qt::AlignRight | Qt::AlignVCenter,
               QString("Page %1 / %2").arg(page + 1).arg(nombrePages()));
    p.restore();
}

void CatalogueImprimable::dessinerCarte(QPainter &p, const QRectF &r, const Produit &prod) const
{
    using namespace dessin;
    p.save();
    QPainterPath forme;
    forme.addRoundedRect(r, 18, 18);
    p.fillPath(forme, Qt::white);
    p.setPen(QPen(BORD, 2));
    p.drawPath(forme);

    // Photo : le haut de la carte, coins du haut arrondis
    const QRectF zonePhoto(r.left(), r.top(), r.width(), 190);
    p.save();
    QPainterPath clip;
    clip.addRoundedRect(QRectF(zonePhoto.left(), zonePhoto.top(), zonePhoto.width(), zonePhoto.height() + 20), 18, 18);
    QPainterPath rect;
    rect.addRect(zonePhoto);
    p.setClipPath(clip.intersected(rect));
    p.fillRect(zonePhoto, fondSaison(prod.saison()));
    dessinerPhoto(p, zonePhoto, prod.image());
    p.restore();

    // Badges : saison à gauche, stock à droite
    if (!prod.saison().isEmpty()) {
        p.setFont(police(17, true));
        const QString nomS = Produit::nomSaison(prod.saison());
        const QRectF badge(r.left() + 14, r.top() + 14, p.fontMetrics().horizontalAdvance(nomS) + 34, 32);
        QPainterPath pb;
        pb.addRoundedRect(badge, 16, 16);
        p.fillPath(pb, QColor(255, 255, 255, 230));
        p.setPen(couleurSaison(prod.saison()));
        Langue::drawText(p, badge, Qt::AlignCenter, nomS);
    }
    {
        p.setFont(police(15, true));
        const bool rupture = prod.stockPaquets() == 0;
        const QString t = rupture ? QString("Rupture") : QString("%1 en stock").arg(prod.stockPaquets());
        const qreal l = p.fontMetrics().horizontalAdvance(t) + 26;
        const QRectF badge(r.right() - 14 - l, r.top() + 14, l, 30);
        QPainterPath pb;
        pb.addRoundedRect(badge, 15, 15);
        p.fillPath(pb, rupture ? QColor("#F6E1DA") : QColor(255, 255, 255, 230));
        p.setPen(rupture ? QColor("#B4432F") : TEAL);
        Langue::drawText(p, badge, Qt::AlignCenter, t);
    }

    const qreal x = r.left() + 20, largeur = r.width() - 40;
    qreal y = zonePhoto.bottom() + 12;
    p.setPen(QColor("#0F6F74"));
    p.setFont(police(27, true));
    Langue::drawText(p, QRectF(x, y, largeur, 36), Qt::AlignLeft | Qt::AlignVCenter, couper(p, prod.nom(), largeur));
    y += 38;

    p.setPen(QPen(QColor("#C4ECE2"), 1.5));
    p.setBrush(QColor(prod.codeAffiche()));
    p.drawEllipse(QRectF(x, y + 5, 18, 18));
    p.setBrush(Qt::NoBrush);
    QStringList details = {prod.couleur(), prod.categorie()};
    if (!prod.matiere().isEmpty())
        details << prod.matiere();
    p.setPen(QColor("#13878A"));
    p.setFont(police(19));
    Langue::drawText(p, QRectF(x + 28, y, largeur - 28, 28), Qt::AlignLeft | Qt::AlignVCenter,
               couper(p, details.join(" · "), largeur - 28));
    y += 30;

    p.setPen(GRIS);
    p.setFont(police(16));
    Langue::drawText(p, QRectF(x, y, largeur, 24), Qt::AlignLeft | Qt::AlignVCenter,
               couper(p, "Tissu : " + (prod.typeTissu().isEmpty() ? QString("—") : prod.typeTissu()), largeur));
    y += 26;

    QStringList compo;
    const QMap<QString, int> m = prod.composition();
    for (const QString &t : Produit::TAILLES)
        if (m.value(t, 0) > 0)
            compo << QString("%1 %2").arg(t).arg(m.value(t));
    p.setFont(police(15));
    Langue::drawText(p, QRectF(x, y, largeur, 24), Qt::AlignLeft | Qt::AlignVCenter,
               couper(p, QString("%1 pièces : %2").arg(prod.totalPieces()).arg(compo.join("  ")), largeur));
    y += 30;

    p.setPen(QPen(BORD, 1.5));
    p.drawLine(QPointF(x, y), QPointF(x + largeur, y));
    y += 8;

    p.setPen(GRIS);
    p.setFont(police(16));
    Langue::drawText(p, QRectF(x, y, largeur, 22), Qt::AlignLeft | Qt::AlignVCenter,
               "Prix d'une pièce : " + dt(prod.prixPiece()));
    y += 22;
    p.setPen(TEAL);
    p.setFont(police(28, true));
    const QString prix = dt(prod.prixPaquet());
    Langue::drawText(p, QRectF(x, y, largeur, 38), Qt::AlignLeft | Qt::AlignVCenter, prix);
    const qreal lp = p.fontMetrics().horizontalAdvance(prix);
    p.setPen(GRIS);
    p.setFont(police(17));
    Langue::drawText(p, QRectF(x + lp + 6, y + 4, largeur - lp - 6, 34), Qt::AlignLeft | Qt::AlignVCenter, "/ paquet");
    y += 38;

    const QString f = m_fournisseurs.value(prod.idFournisseur());
    p.setFont(police(15));
    Langue::drawText(p, QRectF(x, y, largeur, 22), Qt::AlignLeft | Qt::AlignVCenter,
               couper(p, "Fournisseur : " + (f.isEmpty() ? QString("—") : f), largeur));
    p.restore();
}

// ---------- Facture pro forma : une page A4 ----------
// En-tête, émetteur / client, fiche de l'article, puis une ligne par couleur voulue
// (composition d'un paquet, prix d'une pièce, prix du paquet, paquets, montant) et les totaux.

//  ÉLÉMENTS COMMUNS DES PAGES (même style que « Nouvelle commande ») :
//  bandeau en dégradé, cartes blanches, champ avec libellé au-dessus, barre du bas avec boutons.
//  Les couleurs et tailles sont dans STYLE_FORMULAIRE.

// Bandeau du haut : titre, sous-titre et pastille à droite (ex : "PRD-0005")
QFrame *creerEntete(const QString &titre, const QString &sousTitre, const QString &pastille)
{
    auto *entete = new QFrame;
    entete->setObjectName("entete");
    entete->setFixedHeight(96);
    auto *ligne = new QHBoxLayout(entete);
    ligne->setContentsMargins(36, 14, 28, 14);
    auto *textes = new QVBoxLayout;
    textes->setSpacing(4);
    auto *t = new QLabel(titre);
    t->setObjectName("titreEntete");
    auto *s = new QLabel(sousTitre);
    s->setObjectName("sousTitreEntete");
    textes->addWidget(t);
    textes->addWidget(s);
    ligne->addLayout(textes, 1);
    if (!pastille.isEmpty()) {
        auto *p = new QLabel(pastille);
        p->setObjectName("pastilleId");
        p->setAlignment(Qt::AlignCenter);
        p->setMinimumSize(150, 40);
        p->setContentsMargins(18, 0, 18, 0);
        ligne->addWidget(p, 0, Qt::AlignVCenter);
    }
    return entete;
}

// Carte blanche avec son titre (et un petit élément à droite du titre)
QFrame *creerCarte(const QString &titre, QWidget *aDroite)
{
    auto *c = new QFrame;
    c->setObjectName("carte");
    auto *col = new QVBoxLayout(c);
    col->setContentsMargins(24, 16, 24, 20);
    col->setSpacing(12);
    auto *haut = new QHBoxLayout;
    auto *t = new QLabel(titre);
    t->setObjectName("titreCarte");
    haut->addWidget(t);
    haut->addStretch();
    if (aDroite)
        haut->addWidget(aDroite);
    col->addLayout(haut);
    return c;
}

QVBoxLayout *corpsCarte(QFrame *carte)
{
    return static_cast<QVBoxLayout *>(carte->layout());
}

// Champ avec son libellé au-dessus
QWidget *creerChamp(const QString &libelle, QWidget *w)
{
    auto *bloc = new QWidget;
    auto *col = new QVBoxLayout(bloc);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(6);
    auto *l = new QLabel(libelle);
    l->setObjectName("libelle");
    col->addWidget(l);
    col->addWidget(w);
    return bloc;
}

// Barre du bas : un libellé + une valeur à gauche (ex : PRIX DU PAQUET / 1275,000 DT), les boutons à droite
QFrame *creerBarreBas(const QString &libelle, QLabel *valeur, const QList<QPushButton *> &boutons)
{
    auto *barre = new QFrame;
    barre->setObjectName("barreBas");
    auto *ligne = new QHBoxLayout(barre);
    ligne->setContentsMargins(34, 12, 28, 12);
    ligne->setSpacing(12);
    auto *col = new QVBoxLayout;
    col->setSpacing(0);
    auto *l = new QLabel(libelle);
    l->setObjectName("libelleTotal");
    valeur->setObjectName("totalBas");
    col->addWidget(l);
    col->addWidget(valeur);
    ligne->addLayout(col);
    ligne->addStretch();
    for (QPushButton *b : boutons) {
        b->setCursor(Qt::PointingHandCursor);
        ligne->addWidget(b);
    }
    return barre;
}

QPushButton *creerBouton(const QString &texte, const char *style)
{
    auto *b = new QPushButton(texte);
    b->setObjectName(style);   // "annulerBas" (blanc), "enregistrerBas" (dégradé), "dangerBas" (rouge)
    return b;
}

// Zone qui défile (fond clair) contenant un widget
QScrollArea *creerDefilement(QWidget *contenu)
{
    contenu->setObjectName("contenuForm");
    auto *defile = new QScrollArea;
    defile->setObjectName("defileForm");
    defile->setWidget(contenu);
    defile->setWidgetResizable(true);
    defile->setFrameShape(QFrame::NoFrame);
    defile->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    return defile;
}

// Même rendu sur tous les PC pour les champs à flèches et les listes déroulantes.
// Sous Windows 11, Qt 6.7+ dessine les QSpinBox avec son style "windows11" : avec notre feuille de style,
// la zone du chiffre devient trop petite et le nombre ne s'affiche plus (champs XS, S, M… vides).
// Le style de base "Fusion" + la feuille de style donne exactement le rendu prévu.
void tailleFenetre(QWidget *fenetre, int largeur, int hauteur)
{
    fenetre->setProperty("tailleVoulue", QSize(largeur, hauteur));
    QWidget *parent = fenetre->parentWidget() ? fenetre->parentWidget()->window() : nullptr;
    QScreen *ecran = parent && parent->screen() ? parent->screen() : QGuiApplication::primaryScreen();
    const QRect zone = ecran ? ecran->availableGeometry() : QRect(0, 0, largeur, hauteur);
    fenetre->resize(qMin(largeur, zone.width() - 24), qMin(hauteur, zone.height() - 48));
}

void styleFusion(QWidget *racine)
{
    static QStyle *fusion = QStyleFactory::create("Fusion");
    if (!fusion)
        return;
    for (QWidget *w : racine->findChildren<QWidget *>())
        if (qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QComboBox *>(w))
            w->setStyle(fusion);
}

// ---------- Page d'impression commune (catalogue, facture pro forma) ----------
// Bandeau, puis à gauche l'aperçu des feuilles A4 et à droite la carte "Réglages" (options du document,
// nombre d'exemplaires, format PDF / PNG / imprimante), et la barre du bas avec Annuler / Imprimer.
// Renvoie la fonction qui recalcule l'aperçu (à appeler quand une option change).

std::function<void()> pageImpression(QWidget *page, const QString &titreTexte, const QString &sousTitre,
                                     const QString &pastille, const QList<QWidget *> &options,
                                     const CreerDocument &creer, const QString &nomFichier,
                                     const std::function<void()> &fermer, QWidget *aGauche)
{
    auto *apercu = new QScrollArea;
    apercu->setObjectName("apercuImpression");
    apercu->setWidgetResizable(true);
    apercu->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    apercu->setFrameShape(QFrame::NoFrame);

    auto *resume = new QLabel;
    resume->setObjectName("resume");
    resume->setWordWrap(true);
    resume->setTextFormat(Qt::RichText);

    auto *copies = new QSpinBox;
    copies->setRange(1, 99);
    copies->setValue(1);
    copies->setSuffix(" exemplaire(s)");

    auto *sPdf = new QRadioButton("PDF — un document à envoyer ou imprimer");
    auto *sPng = new QRadioButton("PNG — une image par page");
    auto *sImp = new QRadioButton("Imprimante — impression directe");
    auto *sXls = new QRadioButton("Excel — un tableau à modifier (.xlsx)");
    sXls->hide();   // seulement pour les documents qui ont une version Excel
    sPdf->setChecked(true);
    auto *groupe = new QButtonGroup(page);
    groupe->addButton(sPdf, 0);
    groupe->addButton(sPng, 1);
    groupe->addButton(sImp, 2);
    groupe->addButton(sXls, 3);

    auto *info = new QLabel;
    info->setObjectName("infoImpression");
    info->setWordWrap(true);

    // Carte des réglages
    auto *carteReglages = creerCarte("Réglages");
    carteReglages->setFixedWidth(350);
    // sur un petit écran les réglages défilent au lieu d'être écrasés
    auto *defile = new QScrollArea;
    defile->setWidgetResizable(true);
    defile->setFrameShape(QFrame::NoFrame);
    defile->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    defile->setStyleSheet("QScrollArea{background:transparent;border:none;}");
    auto *corpsReglages = new QWidget;
    corpsReglages->setObjectName("corpsReglages");
    corpsReglages->setStyleSheet("QWidget#corpsReglages{background:transparent;}");
    auto *reglages = new QVBoxLayout(corpsReglages);
    reglages->setContentsMargins(0, 0, 4, 0);
    reglages->setSpacing(corpsCarte(carteReglages)->spacing());
    defile->setWidget(corpsReglages);
    defile->viewport()->setAutoFillBackground(false);
    corpsCarte(carteReglages)->addWidget(defile, 1);
    reglages->addWidget(resume);
    for (QWidget *w : options)
        reglages->addWidget(w);
    reglages->addWidget(creerChamp("Nombre d'exemplaires", copies));
    auto *lFormat = new QLabel("Format");
    lFormat->setObjectName("libelle");
    reglages->addWidget(lFormat);
    reglages->addWidget(sPdf);
    reglages->addWidget(sPng);
    reglages->addWidget(sImp);
    reglages->addWidget(sXls);
    // document en plusieurs parties (une fiche par client) : un seul PDF, ou un PDF pour chacune
    auto *fichiers = new QComboBox;
    fichiers->addItem("Un seul fichier PDF");
    fichiers->addItem("Un fichier PDF par fiche");
    fichiers->hide();
    reglages->addWidget(fichiers);
    reglages->addWidget(info);
    reglages->addStretch();

    auto *contenu = new QWidget;
    auto *ligne = new QHBoxLayout(contenu);
    ligne->setContentsMargins(24, 20, 24, 20);   // v46 : mêmes marges des deux côtés
    ligne->setSpacing(20);
    if (aGauche) ligne->addWidget(aGauche);
    ligne->addWidget(apercu, 1);
    ligne->addWidget(carteReglages);

    auto *valeurBas = new QLabel;
    auto *btnAnnuler = creerBouton("Annuler", "annulerBas");
    auto *btnImprimer = creerBouton("Imprimer", "enregistrerBas");
    btnImprimer->setDefault(true);

    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(creerEntete(titreTexte, sousTitre, pastille));
    principal->addWidget(contenu, 1);
    principal->addWidget(creerBarreBas("À IMPRIMER", valeurBas, {btnAnnuler, btnImprimer}));

    auto document = std::make_shared<std::shared_ptr<DocumentImprimable>>();

    auto majInfo = [=]() {
        if (!*document)
            return;
        const int pages = (*document)->nombrePages();
        const int n = copies->value();
        const int parties = int((*document)->parties().size());
        fichiers->setVisible(parties > 1 && groupe->checkedId() == 0);
        btnImprimer->setEnabled(pages > 0);
        info->setVisible(pages > 0);
        if (pages == 0) { valeurBas->setText("—"); return; }
        switch (groupe->checkedId()) {
        case 3: {
            const auto feuilles = (*document)->feuillesExcel();
            int lignes = 0;
            for (const auto &f : feuilles)
                for (const auto &r : f.rangs) if (r.genre == ExcelMaison::Ligne) ++lignes;
            info->setText(QString("Un fichier <b>Excel (.xlsx)</b> : %1 feuille(s), %2 ligne(s), mêmes colonnes et mêmes "
                                  "couleurs que le PDF. L'aperçu montre le fichier tel qu'il s'ouvrira.")
                              .arg(feuilles.size()).arg(lignes));
            valeurBas->setText(QString("Excel · %1 feuille(s)").arg(feuilles.size()));
            break;
        }
        case 0:
            if (parties > 1 && fichiers->currentIndex() == 1) {
                info->setText(QString("<b>%1 fichiers PDF</b>, un par fiche, dans le dossier que vous choisirez.").arg(parties));
                valeurBas->setText(QString("PDF · %1 fichiers").arg(parties));
                break;
            }
            info->setText(QString("Un seul fichier PDF de <b>%1 page(s)</b> (%2 exemplaire(s) × %3 page(s)).")
                              .arg(pages * n).arg(n).arg(pages));
            valeurBas->setText(QString("PDF · %1 page(s)").arg(pages * n));
            break;
        case 1:
            info->setText(QString("<b>%1 image(s) PNG</b> en haute qualité (A4, 300 ppp) : une par page et par "
                                  "exemplaire.").arg(pages * n));
            valeurBas->setText(QString("PNG · %1 image(s)").arg(pages * n));
            break;
        default:
            info->setText(QString("La fenêtre de l'imprimante va s'ouvrir avec <b>%1 copie(s)</b> ; vous pouvez y "
                                  "choisir l'imprimante.").arg(n));
            valeurBas->setText(QString("Imprimante · %1 copie(s)").arg(n));
        }
    };

    auto rafraichir = [=]() {
        QString texte;
        *document = creer(&texte);
        resume->setText(texte);

        auto *pages = new QWidget;
        pages->setObjectName("feuilles");
        auto *pile = new QVBoxLayout(pages);
        pile->setContentsMargins(24, 24, 24, 24);
        pile->setSpacing(24);
        // v46 : la feuille garde une taille de feuille (au plus 760 px de large) au lieu de remplir tout l'écran
        const int largeur = qBound(320, apercu->viewport()->width() - 2 * 24 - 20, 760);
        const double r = qApp->devicePixelRatio();
        const QList<ExcelMaison::Feuille> feuilles = (*document)->feuillesExcel();
        if ((*document)->nombrePages() > 0) sXls->setVisible(!feuilles.isEmpty());   // rien de choisi : on garde le format
        if (feuilles.isEmpty() && (*document)->nombrePages() > 0 && groupe->checkedId() == 3) sPdf->setChecked(true);
        const bool excel = groupe->checkedId() == 3;
        for (int i = 0; excel && i < feuilles.size(); ++i) {   // aperçu Excel : chaque feuille comme dans Excel
            auto *feuille = new QLabel;
            feuille->setPixmap(QPixmap::fromImage(ExcelMaison::apercu(feuilles, i, largeur, r)));
            feuille->setStyleSheet("border:1px solid #DCD2C1;");
            pile->addWidget(feuille, 0, Qt::AlignHCenter);
        }
        const int nbPages = (*document)->nombrePages(), vues = qMin(nbPages, 40);   // très long document : aperçu du début
        if (nbPages == 0) {
            auto *vide = new QLabel((*document)->siVide());
            vide->setAlignment(Qt::AlignCenter);
            vide->setWordWrap(true);
            vide->setStyleSheet("color:#4B6461;font-size:15px;border:none;background:transparent;");
            pile->addStretch();
            pile->addWidget(vide);
        }
        for (int i = 0; !excel && i < vues; ++i) {
            QImage img = (*document)->imagePage(i, largeur * r / double(DocumentImprimable::LARGEUR));
            img.setDevicePixelRatio(r);
            auto *feuille = new QLabel;
            feuille->setObjectName("feuilleApercu");
            feuille->setPixmap(QPixmap::fromImage(img));
            // v46 : un simple trait au lieu d'une ombre (QGraphicsEffect, lent à faire défiler)
            feuille->setStyleSheet("border:1px solid #DCD2C1; border-radius:2px;");
            pile->addWidget(feuille, 0, Qt::AlignHCenter);
        }
        if (!excel && nbPages > vues)
            pile->addWidget(new QLabel(QString("Aperçu des %1 premières pages sur %2 : tout sera imprimé.").arg(vues).arg(nbPages)), 0, Qt::AlignHCenter);
        pile->addStretch();
        apercu->setWidget(pages);
        majInfo();
    };

    QObject::connect(copies, &QSpinBox::valueChanged, page, majInfo);
    QObject::connect(fichiers, &QComboBox::currentIndexChanged, page, majInfo);
    // passer à Excel ou revenir au PDF change l'aperçu ; les autres formats changent seulement le texte
    auto formatAffiche = std::make_shared<int>(0);
    QObject::connect(groupe, &QButtonGroup::idClicked, page, [=](int id) {
        if ((id == 3) != (*formatAffiche == 3)) { *formatAffiche = id; rafraichir(); }
        else { *formatAffiche = id; majInfo(); }
    });
    QObject::connect(btnAnnuler, &QPushButton::clicked, page, fermer);

    QObject::connect(btnImprimer, &QPushButton::clicked, page, [=]() {
        if (!*document)
            return;
        const DocumentImprimable &doc = **document;
        const int n = copies->value();
        QString err;
        static const QRegularExpression interdits("[\\\\/:*?\"<>|\\x00-\\x1F]");   // refusés par Windows dans un nom de fichier
        const auto parties = doc.parties();
        const QString nomParDefaut = QDir::homePath() + "/"
                                     + (parties.size() == 1 ? QString(parties.first().nom).replace(interdits, " ").simplified() + " "
                                                            : nomFichier + "_")
                                     + QDate::currentDate().toString("yyyy-MM-dd");
        switch (groupe->checkedId()) {
        case 3: {   // Excel
            QString f = QFileDialog::getSaveFileName(page, Langue::tr("Enregistrer en Excel"), nomParDefaut + ".xlsx",
                                                     "Classeur Excel (*.xlsx)");
            if (f.isEmpty())
                return;
            if (!f.endsWith(".xlsx", Qt::CaseInsensitive))
                f += ".xlsx";
            if (!ExcelMaison::ecrire(f, doc.feuillesExcel(), &err)) {
                Fenetre::critical(page, "Imprimer", err);
                return;
            }
            if (Fenetre::question(page, "Imprimer", "Fichier enregistré :\n" + QDir::toNativeSeparators(f)
                                                            + "\n\nL'ouvrir maintenant ?") == QMessageBox::Yes)
                QDesktopServices::openUrl(QUrl::fromLocalFile(f));
            break;
        }
        case 0: {   // PDF
            if (parties.size() > 1 && fichiers->currentIndex() == 1) {   // un par fiche
                const QString dossier = QFileDialog::getExistingDirectory(page, Langue::tr("Dossier des fichiers PDF"), QDir::homePath());
                if (dossier.isEmpty())
                    return;
                for (const auto &partie : parties) {
                    const QString base = dossier + "/" + QString(partie.nom).replace(interdits, " ").simplified() + " "
                                         + QDate::currentDate().toString("yyyy-MM-dd");
                    QString f = base + ".pdf";
                    for (int k = 2; QFile::exists(f); ++k) f = base + QString(" (%1).pdf").arg(k);   // ne remplace jamais un fichier
                    if (!partie.document->exporterPdf(f, n, &err)) {
                        Fenetre::critical(page, "Imprimer", err);
                        return;
                    }
                }
                if (Fenetre::question(page, "Imprimer", QString("%1 fichiers PDF enregistrés dans :\n%2\n\nOuvrir le dossier ?")
                                                            .arg(parties.size()).arg(QDir::toNativeSeparators(dossier))) == QMessageBox::Yes)
                    QDesktopServices::openUrl(QUrl::fromLocalFile(dossier));
                break;
            }
            QString f = QFileDialog::getSaveFileName(page, Langue::tr("Enregistrer en PDF"), nomParDefaut + ".pdf",
                                                     "Document PDF (*.pdf)");
            if (f.isEmpty())
                return;
            if (!f.endsWith(".pdf", Qt::CaseInsensitive))
                f += ".pdf";
            if (!doc.exporterPdf(f, n, &err)) {
                Fenetre::critical(page, "Imprimer", err);
                return;
            }
            if (Fenetre::question(page, "Imprimer", "Fichier enregistré :\n" + QDir::toNativeSeparators(f)
                                                            + "\n\nL'ouvrir maintenant ?") == QMessageBox::Yes)
                QDesktopServices::openUrl(QUrl::fromLocalFile(f));
            break;
        }
        case 1: {   // PNG
            QString f = QFileDialog::getSaveFileName(page, Langue::tr("Enregistrer en image PNG"), nomParDefaut + ".png",
                                                     "Image PNG (*.png)");
            if (f.isEmpty())
                return;
            const QStringList crees = doc.exporterPng(f, n, &err);
            if (!err.isEmpty()) {
                Fenetre::critical(page, "Imprimer", err);
                return;
            }
            const QString dossier = QFileInfo(f).absolutePath();
            if (Fenetre::question(page, "Imprimer",
                                      QString("%1 image(s) enregistrée(s) dans :\n%2\n\nOuvrir le dossier ?")
                                          .arg(crees.size()).arg(QDir::toNativeSeparators(dossier)))
                == QMessageBox::Yes)
                QDesktopServices::openUrl(QUrl::fromLocalFile(dossier));
            break;
        }
        default: {   // Imprimante
            QPrinter imprimante(QPrinter::HighResolution);
            imprimante.setPageSize(QPageSize(QPageSize::A4));
            imprimante.setCopyCount(n);
            imprimante.setDocName(doc.titreDocument());
            QPrintDialog dialogue(&imprimante, page);
            dialogue.setWindowTitle(titreTexte);
            if (dialogue.exec() != QDialog::Accepted)
                return;
            if (!doc.imprimer(imprimante, qMax(1, imprimante.copyCount()), &err)) {
                Fenetre::critical(page, "Imprimer", err);
                return;
            }
            Fenetre::information(page, "Imprimer", "Le document a été envoyé à l'imprimante.");
        }
        }
        fermer();
    });

    // Premier aperçu quand la page a sa vraie taille (largeur des feuilles = largeur disponible)
    QTimer::singleShot(0, page, rafraichir);
    styleFusion(page);
    return rafraichir;
}

// Style du formulaire article, identique à la page « Nouvelle commande »
const char *const STYLE_FORMULAIRE = R"(
QFrame#pageForm { background:#FAF6EF; border:none; font-family:'DS Manrope'; }
QFrame#entete { border:none; background:#13878A; }
QLabel#titreEntete { color:white; font-size:20px; font-weight:bold; background:transparent; }
QLabel#sousTitreEntete { color:rgba(255,255,255,0.88); font-size:13px; background:transparent; }
QLabel#pastilleId { color:white; font-size:14px; font-weight:bold; background:transparent;
                    border:1px solid rgba(255,255,255,0.75); border-radius:20px; }
QScrollArea#defileForm, QWidget#contenuForm { background:#FAF6EF; border:none; }
QFrame#carte { background:white; border:1px solid #EAE2D5; border-radius:16px; }
QFrame#carte QLabel { background:transparent; border:none; }
QLabel#titreCarte { color:#13878A; font-size:16px; font-weight:bold; }
QLabel#infoCarte { color:#13878A; font-size:12px; font-weight:bold; }
QLabel#libelle { color:#16363A; font-size:13px; }
QLabel#valeur { color:#13878A; font-size:14px; font-weight:bold; }
QLabel#texte { color:#16363A; font-size:13px; }
QLabel#entetesColonnes { color:#4B6461; font-size:11px; font-weight:bold; }
QLabel#totalLigne { color:#13878A; font-size:15px; font-weight:bold; }
QFrame#carte QLabel#raisons { color:#4B6461; font-size:12px; background:#FAF6EF; border:1px solid #EAE2D5; border-radius:12px; padding:10px; }
QFrame#carte QLabel#apercu { background:#FAF6EF; border:1px dashed #DCD2C1; border-radius:14px; color:#4B6461; font-size:12px; }
QFrame#carte QLabel#photo { background:#FAF6EF; border:none; border-radius:14px; }
QFrame#carte QLabel#caseTaille { background:#FAF6EF; border:1px solid #EAE2D5; border-radius:12px; color:#13878A; font-size:13px; }
QFrame#carte QLabel#caseChoisie { background:#FAF6EF; border:1px solid #13878A; border-radius:12px; color:#13878A; font-size:13px; }
QFrame#carte QLabel#resume { color:#16363A; font-size:13px; }
QFrame#carte QLabel#infoImpression { background:#FAF6EF; border:1px solid #EAE2D5; border-radius:12px; padding:10px;
                                     color:#4B6461; font-size:12px; }
QFrame#ligneProduit { background:#FAF6EF; border:1px solid #EAE2D5; border-radius:14px; }
QFrame#ligneChoisie { background:#FAF6EF; border:1px solid #13878A; border-radius:14px; }
QPushButton#vignetteLigne { background:transparent; border:none; padding:0; }
QDateEdit { background:white; border:1px solid #EAE2D5; border-radius:12px; padding:0 12px; min-height:40px;
    color:#16363A; font-size:13px; }
QDateEdit:focus { border:1px solid #13878A; }
QDateEdit::drop-down { border:none; width:36px; subcontrol-origin:padding; subcontrol-position:center right; }
QDateEdit::down-arrow { image:url(:/icons/chevron_bas.png); width:13px; height:13px; }
QScrollArea#apercuImpression { background:#F3EDE3; border:1px solid #EAE2D5; border-radius:16px; }
QWidget#feuilles { background:#F3EDE3; }
QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QTextEdit {
    background:white; border:1px solid #EAE2D5; border-radius:12px; padding:0 12px; min-height:40px;
    color:#16363A; font-size:13px; selection-background-color:#E4EFEA; selection-color:#13878A; }
QTextEdit { padding:8px 10px; }
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus, QTextEdit:focus { border:1px solid #13878A; }
QComboBox::drop-down { border:none; width:36px; subcontrol-origin:padding; subcontrol-position:center right; }
QComboBox::down-arrow { image:url(:/icons/chevron_bas.png); width:13px; height:13px; }
QComboBox QAbstractItemView { background:white; color:#16363A; border:1px solid #EAE2D5; outline:0;
                              selection-background-color:#F3EDE3; selection-color:#13878A; padding:4px; }
QSpinBox, QDoubleSpinBox { padding-right:30px; }
QSpinBox#taille { padding:0 26px 0 8px; }
QSpinBox::up-button, QDoubleSpinBox::up-button { subcontrol-origin:border; subcontrol-position:top right;
    width:26px; border:none; background:transparent; margin-top:5px; margin-right:4px; }
QSpinBox::down-button, QDoubleSpinBox::down-button { subcontrol-origin:border; subcontrol-position:bottom right;
    width:26px; border:none; background:transparent; margin-bottom:5px; margin-right:4px; }
QSpinBox::up-arrow, QDoubleSpinBox::up-arrow { image:url(:/icons/chevron_haut.png); width:10px; height:10px; }
QSpinBox::down-arrow, QDoubleSpinBox::down-arrow { image:url(:/icons/chevron_bas.png); width:10px; height:10px; }
QRadioButton, QCheckBox { color:#16363A; font-size:13px; spacing:8px; background:transparent; }
QRadioButton::indicator { width:16px; height:16px; border:1px solid #DCD2C1; border-radius:9px; background:white; }
QRadioButton::indicator:checked { border:5px solid #13878A; width:8px; height:8px; }
QCheckBox::indicator { width:16px; height:16px; border:1px solid #DCD2C1; border-radius:5px; background:white; }
QCheckBox::indicator:checked { background:#13878A; border:1px solid #13878A; image:url(:/icons/coche.png); }
QPushButton#secondaire { background:#FAF6EF; color:#13878A; border:1px dashed #DCD2C1; border-radius:12px;
                         padding:8px 18px; font-size:13px; font-weight:bold; }
QPushButton#secondaire:hover { background:#F3EDE3; }
QFrame#barreBas { background:white; border:none; border-top:1px solid #EAE2D5; }
QFrame#barreBas QLabel { background:transparent; }
QLabel#libelleTotal { color:#4B6461; font-size:11px; font-weight:bold; }
QLabel#totalBas { color:#13878A; font-size:20px; font-weight:bold; }
QPushButton#annulerBas, QPushButton#dangerBas { background:white; color:#13878A; border:1px solid #EAE2D5;
    border-radius:11px; min-height:40px; padding:0 20px; font-size:13px; font-weight:bold; }
QPushButton#annulerBas:hover { background:#F3EDE3; }
QPushButton#dangerBas { color:#B4432F; border:1px solid #F6E1DA; }
QPushButton#dangerBas:hover { background:#F6E1DA; }
QPushButton#enregistrerBas { color:white; border:none; border-radius:11px; min-height:40px; padding:0 24px;
    font-size:13px; font-weight:bold; background:#13878A; }
QPushButton#enregistrerBas:hover { background:#13878A; }
QPushButton#enregistrerBas:disabled { background:#EAE2D5; color:#4B6461; }
QScrollBar:vertical { background:transparent; width:10px; margin:4px; }
QScrollBar::handle:vertical { background:#E4EFEA; border-radius:4px; min-height:40px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }
QPushButton#vignetteCouleur { background:transparent; border:none; border-bottom:3px solid transparent;
    border-radius:0; padding:2px 2px 6px 2px; }
QPushButton#vignetteCouleur:hover { border-bottom:3px solid #DCD2C1; }
QPushButton#vignetteCouleur:checked { border-bottom:3px solid #0F6F74; }
QLabel#titreCouleurs { color:#13878A; font-size:13px; font-weight:bold; }
QLabel#nomCouleur { color:#16363A; font-size:11px; }
QLabel#badgeIa { color:#13878A; background:#F3EDE3; border:1px solid #EAE2D5; border-radius:10px;
    padding:2px 10px; font-size:11px; font-weight:bold; }
QFrame#carte QLabel#badgeIa { background:#F3EDE3; border:1px solid #EAE2D5; }
QPushButton#retirerCouleur { background:transparent; border:none; color:#B4432F; font-size:11px; padding:0; }
QPushButton#retirerCouleur:hover { text-decoration:underline; }
QPushButton#ajouterCouleur { background:#FAF6EF; color:#13878A; border:1px dashed #DCD2C1; border-radius:12px;
    font-size:12px; font-weight:bold; }
QPushButton#ajouterCouleur:hover { background:#F3EDE3; }
QPushButton#pastillePalette { border:2px solid #EAE2D5; border-radius:15px; }
QPushButton#pastillePalette:checked { border:3px solid #0F6F74; }
QDialog#fenetreCouleur { background:#FAF6EF; }
)";
//  COULEURS DISPONIBLES (affichage) — le calcul est dans Produit::preparerPhoto / Produit::recolorer
//  Une seule photo est enregistrée ; chaque autre couleur est fabriquée par l'IA puis gardée en mémoire.

// Pastille de couleur (quand il n'y a pas de photo à recolorer)
QPixmap pastilleCouleur(const QString &code, int l, int h)
{
    const qreal r = qApp->devicePixelRatio();
    QPixmap res(qRound(l * r), qRound(h * r));
    res.setDevicePixelRatio(r);
    res.fill(Qt::transparent);
    QPainter p(&res);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#C4ECE2"), 1));
    p.setBrush(QColor(code));
    p.drawRoundedRect(QRectF(0.5, 0.5, l - 1, h - 1), 10, 10);
    return res;
}

// Photo de l'article préparée pour l'IA + images déjà recolorées (une seule fois par couleur)
struct ApercuCouleurs
{
    PhotoIa photo;
    QHash<QString, QImage> cache;

    void charger(const QString &image)
    {
        cache.clear();
        cacheUni.clear();
        photo = image.isEmpty() ? PhotoIa() : Produit::preparerPhoto(QImage(cheminImage(image)), 720);
    }
    bool aPhoto() const { return photo.estValide(); }
    // original = couleur de la photo : on montre la vraie photo, sans retouche
    QImage image(const QString &code, bool original)
    {
        if (!aPhoto())
            return QImage();
        if (original || !QColor(code).isValid())
            return photo.image;
        const QString cle = code.toUpper();
        if (!cache.contains(cle))
            cache.insert(cle, Produit::recolorer(photo, QColor(code)));
        return cache.value(cle);
    }
    QPixmap vignette(const QString &code, bool original, int l, int h)
    {
        if (!aPhoto())
            return pastilleCouleur(code, l, h);
        return photoUnie(code, original, l, h, 8);
    }
    // Photo de la couleur sur le fond uni : fond retiré, article en entier et centré (cartes, détail, vignettes)
    QPixmap photoUnie(const QString &code, bool original, int l, int h, int rayon)
    {
        const QString cle = QString("uni|%1|%2|%3x%4").arg(code.toUpper()).arg(original).arg(l).arg(h);
        if (cacheUni.contains(cle))
            return cacheUni.value(cle);
        const QImage article = recadrerSurArticle(sansFond(photo, image(code, original)));
        const qreal r = qApp->devicePixelRatio();
        QPixmap res(qRound(l * r), qRound(h * r));
        res.setDevicePixelRatio(r);
        res.fill(Qt::transparent);
        QPainter p(&res);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath forme;
        forme.addRoundedRect(0, 0, l, h, rayon, rayon);
        p.setClipPath(forme);
        p.fillRect(QRectF(0, 0, l, h), FOND_PHOTO);
        dessinerArticle(p, QRectF(0, 0, l, h), article, 0.86);
        p.end();
        cacheUni.insert(cle, res);
        return res;
    }
    QHash<QString, QPixmap> cacheUni;
};

// Rangée de vignettes, une par couleur (comme sur les sites des boutiques).
// quandChoisi(i) : clic sur une vignette. retirer : petit lien sous chaque couleur ajoutée (formulaire).
QWidget *creerRangeeCouleurs(ApercuCouleurs &apercu, const QList<Produit::Couleur> &couleurs, int choisi,
                             int l, int h, const std::function<void(int)> &quandChoisi,
                             const std::function<void(int)> &retirer, QWidget *aLaFin)
{
    auto *rangee = new QWidget;
    auto *ligne = new QHBoxLayout(rangee);
    ligne->setContentsMargins(0, 0, 0, 0);
    ligne->setSpacing(8);
    auto *groupe = new QButtonGroup(rangee);
    groupe->setExclusive(true);
    for (int i = 0; i < couleurs.size(); ++i) {
        auto *b = new QPushButton;
        b->setObjectName("vignetteCouleur");
        b->setCheckable(true);
        b->setChecked(i == choisi);
        b->setCursor(Qt::PointingHandCursor);
        b->setIcon(QIcon(apercu.vignette(couleurs[i].second, i == 0, l, h)));
        b->setIconSize(QSize(l, h));
        b->setFixedSize(l + 8, h + 14);
        b->setToolTip(couleurs[i].first + "  " + couleurs[i].second.toUpper()
                      + (i == 0 ? "  (photo d'origine)" : (apercu.aPhoto() ? "  (aperçu IA)" : "")));
        groupe->addButton(b, i);
        QObject::connect(b, &QPushButton::clicked, rangee, [quandChoisi, i]() { quandChoisi(i); });
        if (!retirer) {
            ligne->addWidget(b, 0, Qt::AlignTop);
            continue;
        }
        auto *col = new QVBoxLayout;
        col->setSpacing(2);
        col->addWidget(b, 0, Qt::AlignHCenter);
        auto *nom = new QLabel(couleurs[i].first);
        nom->setObjectName("nomCouleur");
        nom->setAlignment(Qt::AlignCenter);
        nom->setFixedWidth(l + 14);
        col->addWidget(nom);
        if (i == 0) {
            auto *photo = new QLabel("photo");
            photo->setObjectName("nomCouleur");
            photo->setStyleSheet("color:#5AA29B;");
            photo->setAlignment(Qt::AlignCenter);
            col->addWidget(photo);
        } else {
            auto *x = new QPushButton("✕ retirer");
            x->setObjectName("retirerCouleur");
            x->setCursor(Qt::PointingHandCursor);
            QObject::connect(x, &QPushButton::clicked, rangee, [retirer, i]() { retirer(i); });
            col->addWidget(x, 0, Qt::AlignHCenter);
        }
        col->addStretch();
        ligne->addLayout(col);
    }
    if (aLaFin)
        ligne->addWidget(aLaFin, 0, Qt::AlignTop);
    ligne->addStretch();
    return rangee;
}

// Fenêtre « Ajouter une couleur » : palette, code hexadécimal, nom, et aperçu de l'article recoloré par l'IA.
// Renvoie false si l'utilisateur annule.
bool demanderCouleur(QWidget *parent, ApercuCouleurs &apercu, Produit::Couleur &resultat)
{
    QDialog fenetre(parent);
    fenetre.setObjectName("fenetreCouleur");
    fenetre.setWindowTitle("Ajouter une couleur");
    fenetre.setStyleSheet(STYLE_FORMULAIRE);

    auto *carte = creerCarte("Nouvelle couleur de l'article");
    auto *ligne = new QHBoxLayout;
    ligne->setSpacing(22);

    // Aperçu (à gauche)
    auto *colApercu = new QVBoxLayout;
    auto *image = new QLabel;
    image->setObjectName("apercu");
    image->setFixedSize(190, 238);
    image->setAlignment(Qt::AlignCenter);
    image->setWordWrap(true);
    auto *legende = new QLabel(apercu.aPhoto() ? "Aperçu généré par l'IA" : "Sans photo : pastille seulement");
    legende->setObjectName("badgeIa");
    colApercu->addWidget(image);
    colApercu->addWidget(legende, 0, Qt::AlignHCenter);
    colApercu->addStretch();
    ligne->addLayout(colApercu);

    // Choix (à droite) : palette + code + nom
    auto *colChoix = new QVBoxLayout;
    colChoix->setSpacing(12);
    auto *grille = new QGridLayout;
    grille->setSpacing(8);
    auto *groupe = new QButtonGroup(&fenetre);
    for (int i = 0; i < Produit::COULEURS.size(); ++i) {
        auto *b = new QPushButton;
        b->setObjectName("pastillePalette");
        b->setCheckable(true);
        b->setFixedSize(30, 30);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip(Produit::COULEURS[i].first);
        b->setStyleSheet(QString("QPushButton#pastillePalette { background:%1; }").arg(Produit::COULEURS[i].second));
        groupe->addButton(b, i);
        grille->addWidget(b, i / 7, i % 7);
    }
    auto *palette = new QWidget;
    palette->setLayout(grille);
    colChoix->addWidget(creerChamp("Palette", palette));

    auto *code = new QLineEdit("#");
    code->setMaxLength(7);
    code->setPlaceholderText("#RRGGBB");
    auto *pastille = new QLabel;
    pastille->setFixedSize(36, 36);
    auto *reconnue = new QLabel;
    reconnue->setObjectName("libelle");
    auto *ligneCode = new QHBoxLayout;
    ligneCode->setSpacing(10);
    ligneCode->addWidget(code, 1);
    ligneCode->addWidget(pastille);
    ligneCode->addWidget(reconnue, 1);
    auto *blocCode = new QWidget;
    blocCode->setLayout(ligneCode);
    colChoix->addWidget(creerChamp("Code hexadécimal", blocCode));

    auto *nom = new QLineEdit;
    nom->setMaxLength(22);
    nom->setPlaceholderText("Nom (ex : Bordeaux)");
    colChoix->addWidget(creerChamp("Nom de la couleur", nom));
    colChoix->addStretch();
    ligne->addLayout(colChoix, 1);
    corpsCarte(carte)->addLayout(ligne);

    auto *btnNon = creerBouton("Annuler", "annulerBas");
    auto *btnOk = creerBouton("Ajouter la couleur", "enregistrerBas");
    btnOk->setDefault(true);
    auto *boutons = new QHBoxLayout;
    boutons->addStretch();
    boutons->addWidget(btnNon);
    boutons->addWidget(btnOk);

    // Bandeau en dégradé en haut, comme les pages « Nouvel article » / « Modifier l'article »
    QFrame *entete = creerEntete("Ajouter une couleur",
                                 apercu.aPhoto() ? "Choisissez une couleur : l'IA montre l'article dans cette couleur."
                                                 : "Choisissez une couleur dans la palette ou tapez son code.",
                                 QString());
    entete->setFixedHeight(84);
    entete->layout()->setContentsMargins(28, 12, 28, 12);

    auto *corps = new QVBoxLayout;
    corps->setContentsMargins(20, 18, 20, 20);
    corps->setSpacing(16);
    corps->addWidget(carte);
    corps->addLayout(boutons);

    auto *principal = new QVBoxLayout(&fenetre);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(entete);
    principal->addLayout(corps);

    auto majApercu = [&]() {
        const QColor c = lireCouleur(code->text());
        if (!c.isValid()) {
            pastille->setStyleSheet("background:transparent; border:2px dashed #DCD2C1; border-radius:18px;");
            reconnue->setText(code->text().size() > 1 ? "<span style='color:#B4432F;'>code invalide</span>" : "");
            image->setPixmap(QPixmap());
            image->setText("Choisissez une couleur dans la palette ou tapez son code");
            nom->setPlaceholderText("Nom (ex : Bordeaux)");
            btnOk->setEnabled(false);
            return;
        }
        pastille->setStyleSheet(QString("background:%1; border:2px solid #DCD2C1; border-radius:18px;").arg(c.name()));
        reconnue->setText("≈ " + nomProche(c));
        nom->setPlaceholderText("Nom (ex : " + nomProche(c) + ")");
        image->setText(QString());
        image->setPixmap(apercu.vignette(c.name(), false, 190, 238));
        btnOk->setEnabled(true);
    };
    QObject::connect(groupe, &QButtonGroup::idClicked, &fenetre, [&](int i) {
        code->setText(Produit::COULEURS[i].second);
        nom->setText(Produit::COULEURS[i].first);
    });
    QObject::connect(code, &QLineEdit::textEdited, &fenetre, [&](const QString &t) {
        QString propre = t;
        propre.remove('#').remove(' ');
        propre = "#" + propre.left(6).toUpper();
        if (propre != t) {
            code->setText(propre);
            code->setCursorPosition(propre.size());
        }
        // code tapé à la main : le nom de la palette ne correspond plus
        if (groupe->checkedButton()) {
            groupe->setExclusive(false);
            groupe->checkedButton()->setChecked(false);
            groupe->setExclusive(true);
            nom->clear();
        }
    });
    QObject::connect(code, &QLineEdit::textChanged, &fenetre, majApercu);
    QObject::connect(btnNon, &QPushButton::clicked, &fenetre, &QDialog::reject);
    QObject::connect(btnOk, &QPushButton::clicked, &fenetre, &QDialog::accept);
    majApercu();
    styleFusion(&fenetre);

    if (fenetre.exec() != QDialog::Accepted)
        return false;
    const QColor c = lireCouleur(code->text());
    QString n = nom->text().trimmed();
    n.remove(';');
    resultat = {n.isEmpty() ? nomProche(c) : n, c.name().toUpper()};
    return true;
}

//  TENDANCES : anneau en pourcentages (même dessin que CommandeChart du module Commande)
namespace {
const qreal EPAISSEUR_ANNEAU = 12.0;   // épaisseur de l'anneau
const qreal ECART_ANNEAU = 2.0;        // espace (en degrés) entre deux parts
const qreal HAUTEUR_LIGNE = 19.0;      // une ligne de la légende
// mêmes couleurs que le module Commande ; « Autres » en gris
const char *const PALETTE_TENDANCES[] = {"#13878A", "#E2712B", "#5AA29B", "#5AA29B", "#0F6F74", "#E2712B"};
const char *const COULEUR_AUTRES = "#C4ECE2";
bool couleurClaire(const QColor &c) { return c.lightness() > 215; }
}

AnneauTendance::AnneauTendance(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    setAttribute(Qt::WA_TranslucentBackground);
}

void AnneauTendance::setDonnees(const QList<Produit::Stat> &liste, bool couleursReelles, int maxParts)
{
    m_parts.clear();
    m_total = 0;
    int autres = 0;
    for (int i = 0; i < liste.size(); ++i) {
        const Produit::Stat &s = liste[i];
        if (s.ventes <= 0)
            continue;
        m_total += s.ventes;
        // la dernière place est gardée pour « Autres » s'il reste des articles
        if (m_parts.size() < maxParts - 1 || (m_parts.size() == maxParts - 1 && i == liste.size() - 1)) {
            QColor c = couleursReelles ? lireCouleur(s.couleur) : QColor();
            if (!c.isValid())
                c = QColor(PALETTE_TENDANCES[m_parts.size() % 6]);
            m_parts.append({s.nom, s.ventes, c});
        } else {
            autres += s.ventes;
        }
    }
    if (autres > 0)
        m_parts.append({"Autres", autres, QColor(COULEUR_AUTRES)});
    m_survol = -1;
    update();
}

int AnneauTendance::pourcentage(int i) const
{
    return m_total > 0 ? qRound(100.0 * m_parts[i].n / m_total) : 0;
}

// Carré à gauche, centré verticalement (marge pour la part agrandie au survol)
QRectF AnneauTendance::zoneAnneau() const
{
    const qreal cote = qMin<qreal>(qMin(height(), 112), width() * 0.42) - EPAISSEUR_ANNEAU - 6;
    return QRectF(EPAISSEUR_ANNEAU / 2 + 3, (height() - cote) / 2.0, cote, cote);
}

// Lignes de la légende, centrées verticalement à droite de l'anneau
QRectF AnneauTendance::ligneLegende(int i) const
{
    const QRectF r = zoneAnneau();
    const qreal x = r.right() + EPAISSEUR_ANNEAU / 2 + 14;
    const qreal h = qMin(HAUTEUR_LIGNE, height() / qreal(qMax(1, int(m_parts.size()))));
    const qreal y0 = (height() - h * m_parts.size()) / 2.0;
    return QRectF(x, y0 + i * h, width() - x, h);
}

// Part sous la souris : sur l'anneau (distance puis angle) ou sur une ligne de la légende
int AnneauTendance::partSous(const QPointF &pos) const
{
    if (m_total <= 0)
        return -1;
    for (int i = 0; i < m_parts.size(); ++i)
        if (ligneLegende(i).contains(pos))
            return i;

    const QRectF r = zoneAnneau();
    const QPointF c = r.center();
    const qreal dx = pos.x() - c.x(), dy = c.y() - pos.y();
    const qreal dist = qSqrt(dx * dx + dy * dy);
    const qreal rayon = r.width() / 2.0;
    if (dist < rayon - EPAISSEUR_ANNEAU || dist > rayon + EPAISSEUR_ANNEAU)
        return -1;
    qreal angle = qRadiansToDegrees(qAtan2(dx, dy));   // depuis midi, sens des aiguilles d'une montre
    if (angle < 0)
        angle += 360;
    qreal debut = 0;
    for (int i = 0; i < m_parts.size(); ++i) {
        const qreal span = 360.0 * m_parts[i].n / m_total;
        if (angle >= debut && angle < debut + span)
            return i;
        debut += span;
    }
    return -1;
}

void AnneauTendance::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = zoneAnneau();

    // fond de l'anneau
    QPen fond(QColor("#E4EFEA"), EPAISSEUR_ANNEAU);
    fond.setCapStyle(Qt::FlatCap);
    p.setPen(fond);
    p.drawEllipse(r);

    QFont f = font();
    f.setFamily("DS Manrope");

    if (m_total <= 0) {   // aucune vente : anneau vide et message
        f.setPixelSize(12);
        p.setFont(f);
        p.setPen(ModeSombre::texte(QColor("#5AA29B")));
        const qreal x = r.right() + EPAISSEUR_ANNEAU / 2 + 14;
        Langue::drawText(p, QRectF(x, 0, width() - x, height()), Qt::AlignVCenter | Qt::AlignLeft | Qt::TextWordWrap, m_vide);
        return;
    }

    // parts : drawArc compte en 1/16 de degré, à partir de 3 h, sens inverse des aiguilles
    const qreal ecart = m_parts.size() > 1 ? ECART_ANNEAU : 0;
    qreal debut = 90.0;   // midi
    for (int i = 0; i < m_parts.size(); ++i) {
        const Part &part = m_parts[i];
        const qreal span = 360.0 * part.n / m_total;
        const qreal epaisseur = i == m_survol ? EPAISSEUR_ANNEAU + 5 : EPAISSEUR_ANNEAU;
        const int a = qRound((debut - ecart / 2) * 16), l = -qRound((span - ecart) * 16);
        if (couleurClaire(part.couleur)) {   // blanc, crème... : fin contour pour rester visible
            QPen bord(QColor("#DCD2C1"), epaisseur + 2);
            bord.setCapStyle(Qt::FlatCap);
            p.setPen(bord);
            p.drawArc(r, a, l);
        }
        QPen pp(part.couleur, epaisseur);
        pp.setCapStyle(Qt::FlatCap);
        p.setPen(pp);
        p.drawArc(r, a, l);
        debut -= span;
    }

    // centre : la part survolée, sinon la plus vendue (la première du classement)
    const int c = m_survol >= 0 ? m_survol : 0;
    const QColor couleurCentre = couleurClaire(m_parts[c].couleur) || m_parts[c].nom == "Autres"
                                     ? QColor("#0F6F74") : m_parts[c].couleur;
    f.setBold(true);
    f.setPixelSize(qMax(13, int(r.height() / 4.0)));
    p.setFont(f);
    p.setPen(ModeSombre::texte(couleurCentre));
    const QRectF haut(r.left(), r.center().y() - r.height() / 4.0, r.width(), r.height() / 3.0);
    Langue::drawText(p, haut, Qt::AlignHCenter | Qt::AlignBottom, QString("%1%").arg(pourcentage(c)));
    f.setBold(false);
    f.setPixelSize(qMax(9, int(r.height() / 9.5)));
    p.setFont(f);
    p.setPen(ModeSombre::texte(QColor("#5AA29B")));
    const qreal interieur = r.width() - 2 * EPAISSEUR_ANNEAU - 4;
    Langue::drawText(p, QRectF(r.center().x() - interieur / 2, haut.bottom(), interieur, r.height() / 5.0),
               Qt::AlignHCenter | Qt::AlignTop, p.fontMetrics().elidedText(m_parts[c].nom, Qt::ElideRight, int(interieur)));

    // légende : pastille, nom, pourcentage (comme « Répartition des commandes »)
    for (int i = 0; i < m_parts.size(); ++i) {
        const QRectF ligne = ligneLegende(i);
        const bool survol = i == m_survol;

        p.setPen(couleurClaire(m_parts[i].couleur) ? QPen(QColor("#C4ECE2"), 1) : Qt::NoPen);
        p.setBrush(m_parts[i].couleur);
        p.drawEllipse(QPointF(ligne.left() + 4.5, ligne.center().y()), 4.5, 4.5);
        p.setBrush(Qt::NoBrush);

        f.setPixelSize(12);
        f.setBold(true);
        p.setFont(f);
        const QString pct = QString("%1%").arg(pourcentage(i));
        const int lPct = p.fontMetrics().horizontalAdvance("100%") + 2;
        p.setPen(ModeSombre::texte(QColor(survol ? "#0F6F74" : "#1DA19F")));
        Langue::drawText(p, QRectF(ligne.right() - lPct, ligne.top(), lPct, ligne.height()),
                   Qt::AlignRight | Qt::AlignVCenter, pct);

        f.setBold(survol);
        p.setFont(f);
        p.setPen(ModeSombre::texte(QColor("#0F6F74")));
        const QRectF zoneNom(ligne.left() + 15, ligne.top(), ligne.width() - 15 - lPct - 6, ligne.height());
        Langue::drawText(p, zoneNom, Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(m_parts[i].nom, Qt::ElideRight, int(zoneNom.width())));
    }
}

void AnneauTendance::mouseMoveEvent(QMouseEvent *event)
{
    const int i = partSous(event->position());
    if (i != m_survol) {
        m_survol = i;
        update();
    }
    if (i >= 0)
        QToolTip::showText(event->globalPosition().toPoint(),
                           QString("%1 : %2 vente%3 (%4 %)").arg(m_parts[i].nom).arg(m_parts[i].n)
                               .arg(m_parts[i].n > 1 ? "s" : "").arg(pourcentage(i)), this);
    else
        QToolTip::hideText();
}

void AnneauTendance::leaveEvent(QEvent *)
{
    m_survol = -1;
    update();
}

} // namespace ProduitInterface

using namespace ProduitInterface;

// MODULE PRODUIT : page Produits (méthodes de MainWindow déclarées dans mainwindow.h)

// ---------- Plein écran : positions de la page Produits ----------
// (coordonnées dans pageProduits, qui commence sous la barre du haut et à droite de la sidebar)
void MainWindow::placerElementsProduits()
{
    const int L = ui->stackModules->width();
    const int H = ui->stackModules->height();

    // ---------- En haut à droite : « Essayage », « Devis », « Imprimer », « + Ajouter un article » ----------
    QList<QPushButton *> boutons = {ui->btnAjouter, ui->btnPdf};
    if (m_btnDevis)
        boutons << m_btnDevis;
    if (m_btnEssayage)
        boutons << m_btnEssayage;
    if (m_btnBalanceProd)   // Arduino : entrée en stock (balance + couleur)
        boutons << m_btnBalanceProd;
    // droits du poste : ajout et balance pour qui gère le stock, devis pour qui vend
    ui->btnAjouter->setVisible(Droits::peut("produit", Droits::Modifier));
    if (m_btnBalanceProd) m_btnBalanceProd->setVisible(Droits::peut("produit", Droits::Modifier));
    if (m_btnDevis) m_btnDevis->setVisible(Droits::peut("commande", Droits::Modifier));
    boutons.removeIf([](QPushButton *b) { return b->isHidden(); });
    int droite = L - 24;   // plus de bannière (vêtements + phrase) : les boutons sont tout à droite
    for (QPushButton *b : boutons) {
        b->setGeometry(droite - b->width(), 18, b->width(), 38);
        droite = b->x() - 12;
    }

    // ---------- Filtres : Genre, Stock, Matière, Tri ----------
    // Sur la ligne des saisons s'il y a la place, sinon sur une 2e ligne juste en dessous.
    QList<QComboBox *> filtres;
    if (m_comboGenre)
        filtres << m_comboGenre;
    if (m_comboStock)
        filtres << m_comboStock;
    filtres << ui->comboMatiere << ui->comboTri;
    int largeurFiltres = -10;
    for (QComboBox *c : filtres)
        largeurFiltres += c->width() + 10;
    const int finPastilles = ui->chip5->x() + ui->chip5->width();
    const bool uneLigne = L - 24 - largeurFiltres >= finPastilles + 16;
    const int yFiltres = uneLigne ? 96 : 142;
    int x = uneLigne ? L - 24 - largeurFiltres : 24;
    for (QComboBox *c : filtres) {
        c->setGeometry(x, yFiltres, c->width(), 36);
        x += c->width() + 10;
    }
    const int yCartes = uneLigne ? 148 : 190;    // même hauteur que la carte des clients

    // Panneau des tendances à droite, cartes dans tout l'espace restant
    ui->panneau->setGeometry(L - 24 - Gabarit::COLONNE, yCartes, Gabarit::COLONNE, H - yCartes - Gabarit::MARGE);
    ui->zoneCartes->setGeometry(24, yCartes, ui->panneau->x() - 8 - 24, H - yCartes - 48);
    ui->compteur->move(24, H - 42);
    placerTendances();

    // Page ouverte (formulaire, détail, impression) : toute la page Produits, sous la barre du haut
    if (m_pageForm && m_pagePleine)
        m_pageForm->setGeometry(0, 0, L, H);
    else if (m_pageForm)
        m_pageForm->setGeometry(24, 92, L - 48, H - 122);
}

// Panneau « Tendances » : titre, puis trois sections (titre + anneau) qui se partagent la hauteur
void MainWindow::placerTendances()
{
    if (!m_anneauxTendance[0])
        return;
    QLabel *titres[] = {ui->trendSection68, ui->trendSection276, ui->trendSection412};
    const int haut = 66;
    const int largeur = ui->panneau->width() - 32;
    const int section = (ui->panneau->height() - haut - 8) / 3;
    for (int i = 0; i < 3; ++i) {
        const int y = haut + i * section;
        titres[i]->setGeometry(16, y, largeur, 20);
        m_anneauxTendance[i]->setGeometry(16, y + 22, largeur, section - 28);
    }
}

// Une carte = 226 px + 14 px d'espace ; on garde la place de la barre de défilement
int MainWindow::colonnesCartes() const
{
    const int largeur = ui->zoneCartes->width() - 18;
    return qMax(1, (largeur + 14) / (226 + 14));
}

void MainWindow::initialiserModuleProduits()
{
    ui->zoneCartes->viewport()->setAutoFillBackground(false);

    // ---------- Métiers : tri, filtres et recherche (chaque changement réaffiche les cartes) ----------
    ui->comboTri->clear();
    ui->comboTri->addItems({"Trier : Nom (A → Z)", "Trier : Nom (Z → A)", "Trier : Prix croissant",
                            "Trier : Prix décroissant", "Trier : Plus récents", "Trier : Plus vendus"});
    connect(ui->comboTri, &QComboBox::currentIndexChanged, this, [this]() { afficherProduits(); });
    connect(ui->comboMatiere, &QComboBox::currentIndexChanged, this, [this]() { afficherProduits(); });

    // Filtres « Genre » et « Disponibilité au stock » (à côté de la matière et du tri)
    m_comboGenre = new QComboBox(ui->pageProduits);
    m_comboGenre->setObjectName("comboGenre");
    m_comboGenre->addItem("Genre : tous", QString());
    for (const QString &g : Produit::GENRES)
        m_comboGenre->addItem("Genre : " + g, g);
    m_comboGenre->setToolTip("Montrer seulement les articles de ce genre");
    m_comboStock = new QComboBox(ui->pageProduits);
    m_comboStock->setObjectName("comboStock");
    m_comboStock->addItem("Stock : tout", 0);
    m_comboStock->addItem("Stock : disponible", 1);
    m_comboStock->addItem("Stock : faible (≤ 2)", 2);
    m_comboStock->addItem("Stock : en rupture", 3);
    m_comboStock->setToolTip("Disponibilité au stock (paquets, toutes les couleurs)");
    for (QComboBox *c : {m_comboGenre, m_comboStock}) {
        connect(c, &QComboBox::currentIndexChanged, this, [this]() { afficherProduits(); });
        c->show();
    }

    // Nouveau style des 4 listes : pilules blanches en dégradé, flèche ronde, liste déroulante arrondie ;
    // une liste qui filtre (autre chose que « tous ») passe en turquoise clair pour se voir tout de suite
    m_comboGenre->resize(170, 36);
    m_comboStock->resize(190, 36);
    ui->comboMatiere->resize(190, 36);
    ui->comboTri->resize(210, 36);
    for (QComboBox *c : {m_comboGenre, m_comboStock, ui->comboMatiere, ui->comboTri}) {
        c->setCursor(Qt::PointingHandCursor);
        c->setStyleSheet(
            "QComboBox{background:#FFFDF8;"
            "border:1px solid #EAE2D5;border-radius:18px;padding:0 34px 0 16px;color:#13878A;"
            "font-size:12px;font-weight:bold;}"
            "QComboBox:hover{border-color:#13878A;background:#FFFDF8;}"
            "QComboBox[actif=\"true\"]{background:#F3EDE3;"
            "border:1px solid #13878A;color:#13878A;}"
            "QComboBox::drop-down{subcontrol-origin:padding;subcontrol-position:center right;width:24px;height:24px;"
            "margin-right:6px;border:none;border-radius:12px;background:#F3EDE3;}"
            "QComboBox::down-arrow{image:url(:/icons/chevron_bas.png);width:10px;height:10px;}"
            "QComboBox QAbstractItemView{background:white;color:#16363A;border:1px solid #EAE2D5;border-radius:12px;"
            "padding:6px;outline:0;selection-background-color:#F3EDE3;selection-color:#13878A;font-size:12px;}"
            "QComboBox QAbstractItemView::item{min-height:30px;padding:0 10px;border-radius:8px;}");
        connect(c, &QComboBox::currentIndexChanged, this, [c](int i) {
            c->setProperty("actif", c != nullptr && i > 0 && c->objectName() != "comboTri");
            c->style()->unpolish(c);
            c->style()->polish(c);
        });
    }
    // La barre de recherche du haut est commune : elle ne filtre les produits que sur la page Produits
    connect(ui->topSearch, &QLineEdit::textChanged, this, [this]() {
        if (moduleActif(ui->pageProduits))
            afficherProduits();
    });

    // Pastilles de saison : une seule sélectionnée à la fois
    auto *groupeSaisons = new QButtonGroup(this);
    groupeSaisons->setExclusive(true);
    QPushButton *chips[] = {ui->chip1, ui->chip2, ui->chip3, ui->chip4, ui->chip5};
    for (int i = 0; i < 5; ++i) {
        chips[i]->setCheckable(true);
        chips[i]->setCursor(Qt::PointingHandCursor);
        groupeSaisons->addButton(chips[i], i);   // 0 = Toutes, 1..4 = SAISONS[0..3]
    }
    ui->chip1->setChecked(true);
    connect(groupeSaisons, &QButtonGroup::idClicked, this, [this]() { afficherProduits(); });

    // Métier : impression du catalogue (aperçu, nombre d'exemplaires, PDF / PNG / imprimante)
    ui->btnPdf->setText("Imprimer");
    ui->btnPdf->resize(120, ui->btnPdf->height());
    ui->btnPdf->setCursor(Qt::PointingHandCursor);
    ui->btnPdf->setToolTip("Aperçu du catalogue, nombre d'exemplaires, PDF / PNG / imprimante");

    ui->btnAjouter->setCursor(Qt::PointingHandCursor);

    // ---------- Panneau « Tendances » : trois anneaux en pourcentages ----------
    for (int i = 0; i < 3; ++i) {
        m_anneauxTendance[i] = new AnneauTendance(ui->panneau);
        m_anneauxTendance[i]->show();
    }
    placerTendances();

    // ---------- Barre de défilement des cartes : blanche et arrondie (page Produits seulement) ----------
    ui->zoneCartes->verticalScrollBar()->setStyleSheet(
        "QScrollBar:vertical { background:rgba(255,255,255,0.40); width:12px; margin:0; border:none;"
        "                      border-radius:6px; }"
        "QScrollBar::handle:vertical { background:white; border:1px solid #EAE2D5; border-radius:5px;"
        "                              min-height:40px; margin:0 1px; }"
        "QScrollBar::handle:vertical:hover { background:#FAF6EF; border-color:#DCD2C1; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; border:none; background:none; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background:none; }");

#ifdef AVEC_COMMANDE   // devis : avec le module Commande
    // Devis (remplace la facture pro forma) : liste des devis, réponses des clients, nouveau devis
    m_btnDevis = new QPushButton("Devis", ui->pageProduits);
    m_btnDevis->setObjectName("btnDevis");
    m_btnDevis->resize(120, ui->btnPdf->height());
    m_btnDevis->setCursor(Qt::PointingHandCursor);
    m_btnDevis->setToolTip("Devis envoyés aux clients (Confirmer / Refuser par e-mail) et nouveau devis");
    m_btnDevis->setStyleSheet("QPushButton#btnDevis{background:white;color:#13878A;border:1px solid #DCD2C1;border-radius:8px;"
                              "font-weight:bold;}QPushButton#btnDevis:hover{background:#F3EDE3;}"
                              "QPushButton#btnDevis:disabled{color:#5AA29B;}");
    m_btnDevis->show();
    connect(m_btnDevis, &QPushButton::clicked, this, [this]() { ouvrirListeDevis(); });
#endif

    // Essayage IA : corps généré (Femme / Homme, taille), toute la collection sur ce corps
    m_btnEssayage = new QPushButton("Essayage", ui->pageProduits);
    m_btnEssayage->setObjectName("btnEssayage");
    m_btnEssayage->resize(130, 38);
    m_btnEssayage->setCursor(Qt::PointingHandCursor);
    m_btnEssayage->setToolTip("Essayage : photos réalistes d'un corps sans visage portant les articles");
    m_btnEssayage->setStyleSheet("QPushButton#btnEssayage{background:white;color:#13878A;border:1px solid #DCD2C1;"
                                 "border-radius:8px;font-weight:bold;}QPushButton#btnEssayage:hover{background:#F3EDE3;}"
                                 "QPushButton#btnEssayage:pressed{background:#F3EDE3;}"
                                 "QPushButton#btnEssayage:disabled{color:#5AA29B;}");
    m_btnEssayage->show();
    connect(m_btnEssayage, &QPushButton::clicked, this, [this]() { ouvrirEssayage(0); });
#ifdef AVEC_COMMANDE
    Devis::preparerBase();   // table DEVIS + COMMANDE.A_FABRIQUER (créées toutes seules si elles manquent)
#endif
}

// Liste "Toutes matières" : matières des paquets enregistrés (la sélection actuelle est gardée)
void MainWindow::remplirMatieres(const QList<Produit> &tous)
{
    QStringList matieres;
    for (const Produit &p : tous)
        if (!p.matiere().isEmpty() && !matieres.contains(p.matiere(), Qt::CaseInsensitive))
            matieres << p.matiere();
    matieres.sort(Qt::CaseInsensitive);

    const QString actuelle = ui->comboMatiere->currentData().toString();
    QSignalBlocker bloque(ui->comboMatiere);   // pas de réaffichage pendant qu'on remplit la liste
    ui->comboMatiere->clear();
    ui->comboMatiere->addItem("Matière : toutes", QString());
    for (const QString &m : matieres)
        ui->comboMatiere->addItem("Matière : " + m, m);
    const int i = actuelle.isEmpty() ? 0 : ui->comboMatiere->findData(actuelle);
    ui->comboMatiere->setCurrentIndex(i > 0 ? i : 0);
    ui->comboMatiere->setProperty("actif", ui->comboMatiere->currentIndex() > 0);
}

// Applique la recherche, le filtre saison, le filtre matière puis le tri choisi
QList<Produit> MainWindow::filtrerEtTrier(const QList<Produit> &tous) const
{
    // 1) Saison choisie dans les pastilles ("" = toutes)
    QString saison;
    QPushButton *chips[] = {ui->chip2, ui->chip3, ui->chip4, ui->chip5};
    for (int i = 0; i < 4; ++i)
        if (chips[i]->isChecked())
            saison = SAISONS[i].code;

    // 2) Matière ("" = toutes)
    const QString matiere = ui->comboMatiere->currentData().toString();

    // 2 bis) Genre ("" = tous ; Femme et Homme montrent aussi les articles mixtes) et disponibilité au stock
    const QString genre = m_comboGenre ? m_comboGenre->currentData().toString() : QString();
    const int stock = m_comboStock ? m_comboStock->currentData().toInt() : 0;

    // 3) Recherche : chaque mot tapé doit se trouver dans le nom, la catégorie, la matière,
    //    la couleur, la saison ou la description (sans tenir compte des accents ni des majuscules)
    const QStringList mots = sansAccents(ui->topSearch->text()).split(' ', Qt::SkipEmptyParts);

    QList<Produit> resultat;
    for (const Produit &p : tous) {
        if (!saison.isEmpty() && p.saison() != saison)
            continue;
        if (!matiere.isEmpty() && p.matiere().compare(matiere, Qt::CaseInsensitive) != 0)
            continue;
        if (!genre.isEmpty() && p.genre() != genre)   // Homme = seulement les articles Homme (de même pour chaque genre)
            continue;
        if ((stock == 1 && p.stockPaquets() <= 0) || (stock == 2 && (p.stockPaquets() <= 0 || p.stockPaquets() > 2))
            || (stock == 3 && p.stockPaquets() > 0))
            continue;
        if (!mots.isEmpty()) {
            QString nomSaison;
            for (const Saison &sa : SAISONS)
                if (sa.code == p.saison())
                    nomSaison = sa.nom;
            const QString texte = sansAccents(QStringList{p.nom(), p.categorie(), p.matiere(), p.couleur(), p.genre(),
                                                          p.couleurCode(), nomSaison, p.typeTissu(), p.description()}.join(' '));
            bool trouve = true;
            for (const QString &m : mots)
                if (!texte.contains(m)) {
                    trouve = false;
                    break;
                }
            if (!trouve)
                continue;
        }
        resultat.append(p);
    }
    if (!mots.isEmpty()) ui->topSearch->setProperty("nbResultats", int(resultat.size()));   // v48 : bulle « n résultats »

    // 4) Tri
    const int tri = ui->comboTri->currentIndex();
    auto parNom = [](const Produit &a, const Produit &b) {
        return QString::localeAwareCompare(a.nom(), b.nom()) < 0;
    };
    switch (tri) {
    case 0:   // Nom A -> Z
        std::stable_sort(resultat.begin(), resultat.end(), parNom);
        break;
    case 1:   // Nom Z -> A
        std::stable_sort(resultat.begin(), resultat.end(),
                         [&](const Produit &a, const Produit &b) { return parNom(b, a); });
        break;
    case 2:   // Prix du paquet croissant
        std::stable_sort(resultat.begin(), resultat.end(),
                         [](const Produit &a, const Produit &b) { return a.prixPaquet() < b.prixPaquet(); });
        break;
    case 3:   // Prix du paquet décroissant
        std::stable_sort(resultat.begin(), resultat.end(),
                         [](const Produit &a, const Produit &b) { return a.prixPaquet() > b.prixPaquet(); });
        break;
    case 4:   // Plus récents : plus grand identifiant d'abord
        std::stable_sort(resultat.begin(), resultat.end(),
                         [](const Produit &a, const Produit &b) { return a.id() > b.id(); });
        break;
    case 5: { // Plus vendus : quantités vendues dans les commandes (CONTENIR)
        const QMap<int, int> ventes = Produit::ventesParProduit();
        std::stable_sort(resultat.begin(), resultat.end(), [&](const Produit &a, const Produit &b) {
            return ventes.value(a.id(), 0) > ventes.value(b.id(), 0);
        });
        break;
    }
    default:
        break;
    }
    return resultat;
}

void MainWindow::on_btnAjouter_clicked()
{
    formulaire(0);
}

// Construit la liste des cartes, groupées par saison
void MainWindow::afficherProduits()
{
    // Lecture dans Oracle : c'est la classe Produit qui fait la requête (aucun SQL ici)
    QString erreurLecture;
    const QList<Produit> tous = Produit::lister(&erreurLecture);
    remplirMatieres(tous);
    const QList<Produit> produits = filtrerEtTrier(tous);   // recherche + filtres + tri

    // Index de la saison du produit dans SAISONS (-1 = pas encore définie)
    auto indexSaison = [](const Produit &p) {
        for (int i = 0; i < SAISONS.size(); ++i)
            if (SAISONS[i].code == p.saison())
                return i;
        return -1;
    };

    // Une carte de produit
    auto creerCarte = [this, &indexSaison](const Produit &p) {
        auto *carte = new QFrame;
        carte->setObjectName("carte");
        carte->setFixedSize(226, 236);

        auto *tuile = new QLabel(carte);   // image de l'article (ou image par défaut)
        tuile->setObjectName("carteTuile");
        tuile->setGeometry(1, 1, 224, 100);
        QPixmap pm = vignette(p.image(), 224, 100);
        if (pm.isNull()) {   // pas d'image : cintre gris-bleu sur fond clair
            tuile->setAlignment(Qt::AlignCenter);
            tuile->setStyleSheet("background:#F3EDE3; border-top-left-radius:11px; "
                                 "border-top-right-radius:11px;");
            pm = QPixmap(":/icons/placeholder.png")
                     .scaledToHeight(58, Qt::SmoothTransformation);
        }
        tuile->setPixmap(pm);

        const int indexS = indexSaison(p);
        if (indexS >= 0) {
            auto *badge = new QLabel(SAISONS[indexS].nom, carte);
            badge->setGeometry(10, 10, 78, 22);
            badge->setAlignment(Qt::AlignCenter);
            badge->setStyleSheet(QString("background:rgba(255,255,255,0.88); color:%1; border-radius:11px; "
                                         "font-size:11px; font-weight:bold;").arg(SAISONS[indexS].couleur));
        }

        // paquets en stock (toutes couleurs) ; « Rupture » en rouge quand il n'y en a plus
        auto *badgeStock = new QLabel(p.stockPaquets() == 0 ? QString("Rupture")
                                                            : QString("%1 en stock").arg(p.stockPaquets()), carte);
        badgeStock->setAlignment(Qt::AlignCenter);
        badgeStock->setStyleSheet(p.stockPaquets() == 0
                                      ? "background:#F6E1DA; color:#B4432F; border-radius:11px; font-size:11px; font-weight:bold;"
                                      : "background:rgba(255,255,255,0.9); color:#13878A; border-radius:11px; "
                                        "font-size:11px; font-weight:bold;");
        const int largeurBadge = badgeStock->fontMetrics().horizontalAdvance(badgeStock->text()) + 22;
        badgeStock->setGeometry(226 - 10 - largeurBadge, 10, largeurBadge, 22);
        badgeStock->setToolTip(p.stockPaquets() == 0 ? "Rupture de stock : lancez une demande de production"
                                                     : "Paquets en stock (toutes les couleurs)");

        auto *lNom = new QLabel(p.nom(), carte);
        lNom->setObjectName("carteNom");
        lNom->setGeometry(12, 106, 205, 22);
        lNom->setToolTip(p.nom());

        auto *dot = new QLabel(carte);
        dot->setObjectName("carteDot");
        dot->setGeometry(12, 136, 12, 12);
        dot->setStyleSheet("background:" + (p.couleurCode().isEmpty() ? codeCouleur(p.couleur()) : p.couleurCode()) + ";");

        QStringList details = {p.couleur(), p.categorie()};
        if (!p.matiere().isEmpty())
            details << p.matiere();
        auto *lDetail = new QLabel(details.join(" · "), carte);
        lDetail->setObjectName("carteDetail");
        lDetail->setGeometry(30, 132, 185, 20);

        auto *lStock = new QLabel(QString("Paquet XS → XXL · %1 pièces").arg(p.totalPieces()), carte);
        lStock->setObjectName("cartePaquet");
        lStock->setGeometry(12, 154, 205, 18);

        auto *lPrix = new QLabel(QLocale(QLocale::French).toString(double(p.prixPaquet()), 'f', 3) + " DT / paquet", carte);
        lPrix->setObjectName("cartePrix");
        lPrix->setGeometry(12, 170, 205, 22);

        const int id = p.id();
        auto *zoneClic = new QPushButton(carte);   // clic sur la carte -> page détaillée de l'article
        zoneClic->setGeometry(0, 0, 226, 196);
        zoneClic->setFlat(true);
        zoneClic->setStyleSheet("QPushButton { background:transparent; border:none; }"
                                "QPushButton:hover { background:rgba(0,107,112,0.05); border-radius:12px; }");
        zoneClic->setCursor(Qt::PointingHandCursor);
        zoneClic->setToolTip("Voir le détail de l'article");
        connect(zoneClic, &QPushButton::clicked, this, [this, id]() { detail(id); });

        const bool modifiable = Droits::peut("produit", Droits::Modifier);
        const bool supprimable = Droits::peut("produit", Droits::Supprimer);
        auto *btnModif = new QPushButton(modifiable ? "✎  Modifier" : "Voir", carte);
        btnModif->setObjectName("carteModif");
        btnModif->setGeometry(12, 198, supprimable ? 150 : 202, 30);
        btnModif->setCursor(Qt::PointingHandCursor);
        connect(btnModif, &QPushButton::clicked, this, [this, id, modifiable]() { modifiable ? formulaire(id) : detail(id); });

        auto *btnSuppr = new QPushButton("✕", carte);
        btnSuppr->setObjectName("carteSuppr");
        btnSuppr->setGeometry(170, 198, 44, 30);
        btnSuppr->setVisible(supprimable);
        btnSuppr->setCursor(Qt::PointingHandCursor);
        connect(btnSuppr, &QPushButton::clicked, this, [this, id]() { supprimer(id); });
        return carte;
    };

    auto *contenu = new QWidget;
    contenu->setAutoFillBackground(false);
    auto *pile = new QVBoxLayout(contenu);
    pile->setContentsMargins(0, 0, 0, 0);
    pile->setSpacing(10);

    // Ordre des groupes : nouveaux articles, saison en cours, fin de saison, puis les autres
    const int cour = ((QDate::currentDate().month() % 12) / 3 + 3) % 4;
    const int prec = (cour + 3) % 4;
    // Tri par défaut (Nom A -> Z) : cartes groupées par saison.
    // Autre tri choisi : une seule liste dans l'ordre du tri (sinon le n°1 pourrait être en bas de page).
    const int TOUS = 99;
    const bool parSaison = ui->comboTri->currentIndex() == 0;
    const QList<int> ordre = parSaison ? QList<int>{-1, cour, prec, (cour + 1) % 4, (cour + 2) % 4}
                                       : QList<int>{TOUS};

    for (int g : ordre) {
        QList<Produit> liste;
        for (const Produit &p : produits)
            if (g == TOUS || indexSaison(p) == g)
                liste.append(p);
        if (liste.isEmpty())
            continue;

        QString statut;
        if (g == cour)
            statut = "<span style='color:#13878A;'>● De saison</span>";
        else if (g == prec)
            statut = "<span style='color:#E2712B;'>● Fin de saison</span>";
        else if (g < 0)
            statut = "<span style='color:#4B6461;'>saison à définir par l'IA</span>";
        QString titreGroupe = g < 0 ? QString("Nouveaux articles") : (g == TOUS ? QString() : SAISONS[g].nom);
        if (g == TOUS) {   // ex : "Trier : Plus vendus" -> "Plus vendus"
            titreGroupe = ui->comboTri->currentText().section(':', 1).trimmed();
            statut.clear();
        }
        pile->addWidget(new QLabel(
            QString("<span style='font-size:15px;font-weight:bold;color:#13878A;'>%1</span> &nbsp; %2 &nbsp; "
                    "<span style='color:#4B6461;'>%3 article(s)</span>")
                .arg(titreGroupe, statut)
                .arg(liste.size())));

        auto *zone = new QWidget;
        auto *grille = new QGridLayout(zone);
        grille->setContentsMargins(0, 0, 0, 0);
        grille->setSpacing(14);
        grille->setAlignment(Qt::AlignTop | Qt::AlignLeft);
        m_colonnes = colonnesCartes();   // 3 cartes par ligne en 1280 px, plus en plein écran
        for (int i = 0; i < liste.size(); ++i)
            grille->addWidget(creerCarte(liste[i]), i / m_colonnes, i % m_colonnes);
        pile->addWidget(zone);
        pile->addSpacing(8);
    }

    if (produits.isEmpty()) {
        QString message;
        if (!erreurLecture.isEmpty())
            message = "Impossible de lire la base :\n" + erreurLecture;
        else if (tous.isEmpty())
            message = "Aucun paquet pour le moment.\nCliquez sur « + Ajouter un article ».";
        else
            message = "Aucun paquet ne correspond à votre recherche ou à vos filtres.";
        auto *vide = new QLabel(message);
        vide->setStyleSheet("color:#4B6461; font-size:13px; background:transparent;");
        pile->addWidget(vide);
    }
    pile->addStretch();
    ui->zoneCartes->setWidget(contenu);   // remplace (et supprime) l'ancien contenu

    // Compteurs (la saison est calculée en C++, on compte donc sur la liste déjà lue)
    const int n = tous.size();
    ui->compteur->setText(produits.size() == n ? QString("Affichage de %1 article(s)").arg(n)
                                               : QString("Affichage de %1 article(s) sur %2").arg(produits.size()).arg(n));
    ui->chip1->setText(QString("Toutes (%1)").arg(n));
    afficherTendances();   // les ventes peuvent avoir changé (produit supprimé, nouvelle commande)
    QPushButton *chips[] = {ui->chip2, ui->chip3, ui->chip4, ui->chip5};
    for (int i = 0; i < 4; ++i) {
        int nb = 0;
        for (const Produit &p : tous)
            if (p.saison() == SAISONS[i].code)
                ++nb;
        chips[i]->setText(QString("%1 (%2)").arg(SAISONS[i].nom).arg(nb));
    }
}

// Affiche ou cache le catalogue (cartes, filtres, tendances) : il est remplacé par le formulaire
void MainWindow::basculerCatalogue(bool visible)
{
    QWidget *elements[] = {ui->chip1, ui->chip2, ui->chip3, ui->chip4, ui->chip5, ui->comboMatiere,
                           ui->comboTri, ui->compteur, ui->zoneCartes, ui->panneau};
    for (QWidget *w : elements)
        w->setVisible(visible);
    for (QWidget *w : {static_cast<QWidget *>(m_comboGenre), static_cast<QWidget *>(m_comboStock)})
        if (w)
            w->setVisible(visible);
    if (m_btnEssayage)
        m_btnEssayage->setEnabled(visible);
    ui->btnAjouter->setEnabled(visible);
    ui->btnPdf->setEnabled(visible);
    if (m_btnDevis)
        m_btnDevis->setEnabled(visible);
}

// Ferme le formulaire et réaffiche le catalogue
void MainWindow::fermerFormulaire()
{
    if (m_pageForm) {
        m_pageForm->deleteLater();
        m_pageForm = nullptr;
    }
    basculerCatalogue(true);
}

// Ouvre une page (formulaire, détail ou impression) à la place du catalogue, dans la page Produits
QFrame *MainWindow::ouvrirPage(bool pleinePage)
{
    auto *page = new QFrame(ui->pageProduits);   // dans la page Produits du stackModules
    page->setObjectName("pageForm");
    m_pagePleine = pleinePage;
    m_pageForm = page;
    placerElementsProduits();   // position de la page (pleine page : toute la page Produits)
    page->setStyleSheet(STYLE_FORMULAIRE);   // même style pour toutes les pages (formulaire, détail, impression)
    basculerCatalogue(false);
    page->show();
    page->raise();
    QTimer::singleShot(0, page, [page] { EntreePage::jouer(page); });   // v46 : une fois remplie, la page monte
    return page;
}

// Formulaire d'ajout (id = 0) ou de modification (id > 0) d'un paquet, dans le même style que
// « Nouvelle commande » : bandeau en dégradé, cartes par section, libellés au-dessus des champs,
// barre du bas avec le prix du paquet et les boutons. Aucun SQL ici : tout passe par la classe Produit.
void MainWindow::formulaire(int id)
{
    if (!Droits::exiger(this, "produit", Droits::Modifier)) return;
    if (m_pageForm)
        return;   // une page est déjà ouverte
    QFrame *page = ouvrirPage(true);
    page->setProperty("saisie", true);       // bouton « + » : demande avant de quitter un formulaire

    auto carte = [](const QString &titre, QWidget *aDroite = nullptr) { return creerCarte(titre, aDroite); };
    auto champ = [](const QString &libelle, QWidget *w) { return creerChamp(libelle, w); };
    QFrame *entete = creerEntete(id ? "Modifier l'article" : "Nouvel article",
                                 "Renseignez l'article, puis le stock, la composition et le prix de chaque couleur. "
                                 "L'IA propose la saison automatiquement.",
                                 QString("PRD-%1").arg(id ? id : Produit::prochainId(), 4, 10, QChar('0')));

    // ---------- Carte 1 : informations générales ----------
    auto *nom = new QLineEdit;
    nom->setMaxLength(100);
    nom->setPlaceholderText("Ex : Pantalon lin été");

    auto *categorie = new QComboBox;
    preparerListe(categorie, {"Pantalon", "Robe", "Jupe", "Pull", "Kaftan", "Chemise", "Veste"},
                  Produit::listerCategories(), "catégorie", page);
    auto *matiere = new QComboBox;
    preparerListe(matiere, {"Lin", "Laine", "Coton", "Soie", "Viscose", "Velours", "Denim", "Satin"},
                  Produit::listerMatieres(), "matière", page);
    auto *tissu = new QComboBox;
    preparerListe(tissu, Produit::tissusConnus(), Produit::listerTypesTissu(), "type de tissu", page);
    tissu->setCurrentIndex(tissu->findText("Toile"));
    tissu->setProperty("dernier", tissu->currentIndex());

    // Couleur : liste + "Autre couleur…" (code hexadécimal reconnu en direct)
    auto *couleur = new QComboBox;
    for (const auto &c : COULEURS) {
        QPixmap pastille(14, 14);
        pastille.fill(QColor(c.second));
        couleur->addItem(QIcon(pastille), c.first);
    }
    couleur->addItem("Autre couleur…");
    const int iAutre = couleur->count() - 1;

    // Genre (filtre « Genre » et essayage IA) : proposé d'après la catégorie, modifiable
    auto *genre = new QComboBox;
    for (const QString &g : Produit::GENRES)
        genre->addItem(g, g);
    auto genreTouche = std::make_shared<bool>(false);   // l'utilisateur a choisi lui-même
    auto proposerGenre = [=]() {
        if (!*genreTouche)
            genre->setCurrentIndex(genre->findData(Produit::deduireGenre(categorie->currentText(), nom->text())));
    };
    connect(categorie, &QComboBox::currentTextChanged, page, proposerGenre);
    connect(genre, &QComboBox::activated, page, [genreTouche]() { *genreTouche = true; });
    proposerGenre();

    auto *fournisseur = new QComboBox;   // clé étrangère ID_FOURNISSEUR
    fournisseur->addItem("Choisir un fournisseur…", 0);
    for (const auto &f : Produit::listerFournisseurs())
        fournisseur->addItem(f.second, f.first);

    // Ligne "Autre couleur" : nom + code #RRGGBB + pastille + couleur reconnue
    auto *autre = new QWidget;
    auto *ligneAutre = new QHBoxLayout(autre);
    ligneAutre->setContentsMargins(0, 0, 0, 0);
    ligneAutre->setSpacing(12);
    auto *autreNom = new QLineEdit;
    autreNom->setMaxLength(22);   // COULEUR = VARCHAR2(30) : nom + " #RRGGBB"
    autreNom->setPlaceholderText("Nom (ex : Bordeaux)");
    auto *autreCode = new QLineEdit;
    autreCode->setObjectName("codeCouleur");
    autreCode->setPlaceholderText("#RRGGBB");
    autreCode->setMaxLength(7);
    autreCode->setText("#");   // le # est déjà écrit : on tape seulement les chiffres
    connect(autreCode, &QLineEdit::textEdited, page, [=](const QString &t) {
        QString propre = t;
        propre.remove('#').remove(' ');
        propre = "#" + propre.left(6).toUpper();
        if (propre != t) {
            autreCode->setText(propre);
            autreCode->setCursorPosition(propre.size());
        }
    });
    auto *autrePastille = new QLabel;
    autrePastille->setObjectName("pastille");
    autrePastille->setFixedSize(36, 36);
    auto *autreInfo = new QLabel;
    autreInfo->setObjectName("libelle");
    auto *blocPastille = new QWidget;
    auto *lignePastille = new QHBoxLayout(blocPastille);
    lignePastille->setContentsMargins(0, 0, 0, 0);
    lignePastille->setSpacing(10);
    lignePastille->addWidget(autrePastille);
    lignePastille->addWidget(autreInfo, 1);
    ligneAutre->addWidget(champ("Nom de la couleur", autreNom), 2);
    ligneAutre->addWidget(champ("Code hexadécimal", autreCode), 1);
    ligneAutre->addWidget(champ("Aperçu", blocPastille), 1);
    autre->setVisible(false);
    auto majPastille = [=]() {
        const QString texte = autreCode->text().trimmed();
        const QColor c = lireCouleur(texte);
        if (c.isValid()) {
            autrePastille->setStyleSheet(QString("QLabel#pastille { background-color:%1; border:2px solid #DCD2C1; "
                                                 "border-radius:18px; }").arg(c.name()));
            autreInfo->setText("≈ " + nomProche(c));
            autreNom->setPlaceholderText("Nom (ex : " + nomProche(c) + ")");
        } else {
            autrePastille->setStyleSheet("QLabel#pastille { background-color:transparent; border:2px dashed #DCD2C1; "
                                         "border-radius:18px; }");
            autreInfo->setText(texte.isEmpty() || texte == "#"
                                   ? QString() : QString("<span style='color:#B4432F;'>code invalide</span>"));
            autreNom->setPlaceholderText("Nom (ex : Bordeaux)");
        }
    };
    connect(autreCode, &QLineEdit::textChanged, page, majPastille);
    connect(couleur, &QComboBox::currentIndexChanged, page, [=](int i) { autre->setVisible(i == iAutre); });
    majPastille();

    auto *carteInfos = carte("Informations générales");
    auto *grilleInfos = new QGridLayout;
    grilleInfos->setHorizontalSpacing(20);
    grilleInfos->setVerticalSpacing(14);
    grilleInfos->addWidget(champ("Nom du produit", nom), 0, 0, 1, 2);
    grilleInfos->addWidget(champ("Catégorie", categorie), 0, 2);
    grilleInfos->addWidget(champ("Matière", matiere), 0, 3);
    grilleInfos->addWidget(champ("Type de tissu", tissu), 1, 0);
    grilleInfos->addWidget(champ("Couleur sur la photo", couleur), 1, 1);
    grilleInfos->addWidget(champ("Genre", genre), 1, 2);
    grilleInfos->addWidget(champ("Fournisseur", fournisseur), 1, 3);   // le stock est saisi par couleur (carte 3)
    grilleInfos->addWidget(autre, 2, 0, 1, 4);
    for (int c = 0; c < 4; ++c)
        grilleInfos->setColumnStretch(c, 1);
    static_cast<QVBoxLayout *>(carteInfos->layout())->addLayout(grilleInfos);

    // ---------- Carte 2 : photo et description ----------
    auto chemin = std::make_shared<QString>();
    // Couleurs disponibles (carte 6) : photo préparée pour l'IA, autres couleurs, vignette choisie
    auto apercuIa = std::make_shared<ApercuCouleurs>();
    auto autres = std::make_shared<QList<Produit::Couleur>>();
    auto choisie = std::make_shared<int>(0);
    auto majCouleurs = std::make_shared<std::function<void()>>([]() {});
    auto *apercu = new QLabel("Aucune image");
    apercu->setObjectName("apercu");
    apercu->setFixedSize(200, 130);
    apercu->setAlignment(Qt::AlignCenter);
    auto *btnImage = new QPushButton("Choisir une image…");
    btnImage->setObjectName("secondaire");
    btnImage->setCursor(Qt::PointingHandCursor);
    auto majApercu = [=]() {
        const QPixmap pm = vignette(*chemin, 200, 130);
        if (pm.isNull()) {
            apercu->setPixmap(QPixmap());
            apercu->setText("Aucune image");
        } else {
            apercu->setPixmap(pm);
        }
    };
    connect(btnImage, &QPushButton::clicked, page, [=]() {
        const QString f = QFileDialog::getOpenFileName(page, Langue::tr("Choisir une image"), QString(),
                                                       "Images (*.png *.jpg *.jpeg *.bmp)");
        if (!f.isEmpty()) {
            *chemin = f;
            majApercu();
            apercuIa->charger(f);   // nouvelle photo : l'IA la prépare (fond / article)
            (*majCouleurs)();
        }
    });
    auto *description = new QTextEdit;
    description->setPlaceholderText("Coupe, finitions, conseils d'entretien…");
    description->setAcceptRichText(false);
    description->setFixedHeight(140);
    description->setMinimumWidth(150);

    auto *cartePhoto = carte("Photo et description");
    auto *lignePhoto = new QHBoxLayout;
    lignePhoto->setSpacing(20);
    auto *colPhoto = new QVBoxLayout;
    colPhoto->setSpacing(10);
    auto *lPhoto = new QLabel("Photo du produit");
    lPhoto->setObjectName("libelle");
    colPhoto->addWidget(lPhoto);
    colPhoto->addWidget(apercu);
    colPhoto->addWidget(btnImage);
    lignePhoto->addLayout(colPhoto);
    lignePhoto->addWidget(champ("Description", description), 1, Qt::AlignTop);
    static_cast<QVBoxLayout *>(cartePhoto->layout())->addLayout(lignePhoto);
    static_cast<QVBoxLayout *>(cartePhoto->layout())->addStretch();   // contenu calé en haut de la carte

    // ---------- Carte 3 : stock et composition par couleur ----------
    // Une ligne par couleur disponible (la couleur de la photo en premier, puis les couleurs ajoutées
    // dans la carte « Couleurs disponibles ») : pièces de chaque taille dans un paquet, paquets déjà
    // en stock et prix d'une pièce de CETTE couleur. Les valeurs sont gardées dans « stocks »,
    // dans le même ordre que la rangée de couleurs (Produit::StockCouleur, colonne STOCK_COULEURS).
    auto stocks = std::make_shared<QList<Produit::StockCouleur>>();
    {
        Produit::StockCouleur s;   // nouvel article : 5 pièces par taille, 0 paquet
        for (const QString &t : Produit::TAILLES)
            s.composition[t] = 5;
        stocks->append(s);
    }
    auto courantes = std::make_shared<QList<Produit::Couleur>>();   // couleurs des lignes affichées
    auto totauxLignes = std::make_shared<QList<QLabel *>>();         // « total / paquet » de chaque ligne
    auto signatureLignes = std::make_shared<QString>();              // lignes reconstruites seulement si elle change
    auto majTotaux = std::make_shared<std::function<void()>>([]() {});
    const std::weak_ptr<std::function<void()>> majCouleursFaible = majCouleurs;
    auto relancerCouleurs = [majCouleursFaible]() {
        if (auto f = majCouleursFaible.lock())
            (*f)();
    };

    auto *nbPieces = new QLabel;
    nbPieces->setObjectName("infoCarte");
    auto *carteCompo = carte("Stock et composition par couleur", nbPieces);
    auto *aideCompo = new QLabel("Une ligne par couleur : pièces de chaque taille dans un paquet, paquets déjà en "
                                 "stock et prix d'une pièce : le prix du paquet de chaque couleur est calculé à droite.");
    aideCompo->setObjectName("texte");
    aideCompo->setWordWrap(true);
    corpsCarte(carteCompo)->addWidget(aideCompo);
    auto *grilleCompo = new QGridLayout;
    grilleCompo->setHorizontalSpacing(12);
    grilleCompo->setVerticalSpacing(8);
    corpsCarte(carteCompo)->addLayout(grilleCompo);
    const int nbT = Produit::TAILLES.size();
    const int cStock = nbT + 1, cPrix = nbT + 2, cTotal = nbT + 3, nbColonnes = nbT + 4;
    for (int i = 1; i <= nbT; ++i)
        grilleCompo->setColumnStretch(i, 2);
    grilleCompo->setColumnStretch(cStock, 3);
    grilleCompo->setColumnStretch(cPrix, 3);
    grilleCompo->setColumnStretch(cTotal, 3);

    // (Re)construit les lignes à partir de la liste des couleurs (appelée par la carte 6 à chaque changement)
    auto majLignesStock = std::make_shared<std::function<void(const QList<Produit::Couleur> &)>>();
    *majLignesStock = [=](const QList<Produit::Couleur> &liste) {
        // autant de lignes que de couleurs : une couleur ajoutée reprend la composition et le prix
        // de la couleur de la photo, avec 0 paquet en stock
        while (stocks->size() < liste.size()) {
            Produit::StockCouleur s = stocks->first();
            s.paquets = 0;
            stocks->append(s);
        }
        while (stocks->size() > liste.size())
            stocks->removeLast();
        for (int i = 0; i < liste.size(); ++i)
            (*stocks)[i].code = liste[i].second.toUpper();
        *courantes = liste;

        QString signature = QString::number(*choisie) + (apercuIa->aPhoto() ? *chemin : QString());
        for (const Produit::Couleur &c : liste)
            signature += "|" + c.first + c.second;
        if (signature == *signatureLignes) {
            (*majTotaux)();
            return;
        }
        *signatureLignes = signature;

        while (QLayoutItem *it = grilleCompo->takeAt(0)) {   // anciennes lignes
            if (it->widget()) {
                it->widget()->hide();          // cachée tout de suite (supprimée au retour dans la boucle d'événements)
                it->widget()->deleteLater();
            }
            delete it;
        }
        totauxLignes->clear();

        auto titreColonne = [&](const QString &texte, int col, Qt::Alignment a) {
            auto *l = new QLabel(texte);
            l->setObjectName("entetesColonnes");
            l->setAlignment(a);
            grilleCompo->addWidget(l, 0, col);
        };
        titreColonne("COULEUR", 0, Qt::AlignCenter);
        for (int t = 0; t < nbT; ++t)
            titreColonne(Produit::TAILLES[t], t + 1, Qt::AlignCenter);
        titreColonne("PAQUETS EN STOCK", cStock, Qt::AlignLeft | Qt::AlignVCenter);
        titreColonne("PRIX D'UNE PIÈCE", cPrix, Qt::AlignLeft | Qt::AlignVCenter);
        titreColonne("TOTAL / PAQUET", cTotal, Qt::AlignRight | Qt::AlignVCenter);

        for (int i = 0; i < liste.size(); ++i) {
            const int ligne = i + 1;
            const Produit::StockCouleur s = (*stocks)[i];
            auto *fond = new QFrame;   // fond arrondi derrière la ligne (ajouté en premier : reste derrière)
            fond->setObjectName(i == *choisie ? "ligneChoisie" : "ligneProduit");
            grilleCompo->addWidget(fond, ligne, 0, 1, nbColonnes);

            // vignette de la couleur (photo recolorée par l'IA) + nom
            auto *bloc = new QWidget;
            auto *colBloc = new QVBoxLayout(bloc);
            colBloc->setContentsMargins(10, 6, 4, 6);
            colBloc->setSpacing(2);
            auto *vig = new QPushButton;
            vig->setObjectName("vignetteLigne");
            vig->setIcon(QIcon(apercuIa->vignette(liste[i].second, i == 0, 34, 42)));
            vig->setIconSize(QSize(34, 42));
            vig->setFixedSize(40, 48);
            vig->setCursor(Qt::PointingHandCursor);
            vig->setToolTip("Voir la couleur " + liste[i].first + "  " + liste[i].second.toUpper());
            connect(vig, &QPushButton::clicked, page, [=]() {
                *choisie = i;
                relancerCouleurs();
            });
            auto *nomC = new QLabel(liste[i].first);
            nomC->setObjectName("nomCouleur");
            nomC->setAlignment(Qt::AlignCenter);
            nomC->setFixedWidth(78);
            nomC->setToolTip(liste[i].first);
            colBloc->addWidget(vig, 0, Qt::AlignHCenter);
            colBloc->addWidget(nomC, 0, Qt::AlignHCenter);
            grilleCompo->addWidget(bloc, ligne, 0);

            for (int t = 0; t < nbT; ++t) {
                const QString taille = Produit::TAILLES[t];
                auto *sb = new QSpinBox;
                sb->setRange(0, 999);
                sb->setValue(s.composition.value(taille, 0));
                sb->setAlignment(Qt::AlignCenter);
                sb->setObjectName("taille");
                sb->setMinimumWidth(62);
                connect(sb, &QSpinBox::valueChanged, page, [=](int v) {
                    if (i < stocks->size())
                        (*stocks)[i].composition[taille] = v;
                    (*majTotaux)();
                });
                grilleCompo->addWidget(sb, ligne, t + 1);
            }
            auto *paquets = new QSpinBox;
            paquets->setRange(0, 999999);
            paquets->setSuffix(" paquet(s)");
            paquets->setValue(s.paquets);
            paquets->setMinimumWidth(120);
            connect(paquets, &QSpinBox::valueChanged, page, [=](int v) {
                if (i < stocks->size())
                    (*stocks)[i].paquets = v;
                (*majTotaux)();
            });
            grilleCompo->addWidget(paquets, ligne, cStock);
            auto *prixLigne = new QDoubleSpinBox;
            prixLigne->setRange(0, 999999.999);
            prixLigne->setDecimals(3);
            prixLigne->setSuffix(" DT");
            prixLigne->setValue(s.prixPiece);
            prixLigne->setMinimumWidth(120);
            connect(prixLigne, &QDoubleSpinBox::valueChanged, page, [=](double v) {
                if (i < stocks->size())
                    (*stocks)[i].prixPiece = v;
                (*majTotaux)();
            });
            grilleCompo->addWidget(prixLigne, ligne, cPrix);
            auto *total = new QLabel("—");
            total->setObjectName("totalLigne");
            total->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            total->setContentsMargins(0, 0, 18, 0);
            grilleCompo->addWidget(total, ligne, cTotal);
            totauxLignes->append(total);
        }
        styleFusion(carteCompo);   // chiffres visibles dans les champs XS, S, M… sous Windows 11
        (*majTotaux)();
    };

    // Bas de page : prix du paquet (couleur choisie) en direct + boutons
    auto *totalBas = new QLabel("0,000 DT");
    auto *btnNon = creerBouton("Annuler", "annulerBas");
    auto *btnOk = creerBouton(id ? "Enregistrer les modifications" : "Enregistrer l'article", "enregistrerBas");
    btnOk->setDefault(true);
    QFrame *barre = creerBarreBas("PRIX DU PAQUET (COULEUR CHOISIE)", totalBas, {btnNon, btnOk});

    auto enDinars = [](double v) { return QLocale(QLocale::French).toString(double(v), 'f', 3) + " DT"; };
    *majTotaux = [=]() {
        // total de chaque ligne + stock total
        int paquetsTotal = 0;
        for (int k = 0; k < stocks->size(); ++k) {
            const Produit::StockCouleur &sk = (*stocks)[k];
            paquetsTotal += sk.paquets;
            if (k < totauxLignes->size())
                (*totauxLignes)[k]->setText(sk.prixPiece > 0 ? enDinars(sk.prixPaquet()) : QString("—"));
        }
        nbPieces->setText(QString("%1 paquet(s) en stock · %2 couleur(s)").arg(paquetsTotal).arg(stocks->size()));

        // bas de page : prix du paquet de la couleur choisie
        const int i = qBound(0, *choisie, int(stocks->size()) - 1);
        const Produit::StockCouleur s = stocks->value(i);
        totalBas->setText(enDinars(s.prixPaquet()));
    };

    // ---------- Carte 5 : métier innovant, IA qui détecte la saison ----------
    // Elle relit les champs à chaque changement (matière, tissu, coupe, couleur) et compare
    // aussi avec les paquets déjà enregistrés (apprentissage) : voir Produit::predireSaison (produit.cpp).
    const QList<Produit> historique = Produit::lister();
    auto iaSaison = std::make_shared<QString>();   // dernière saison proposée par l'IA

    auto *confiance = new QLabel;
    confiance->setObjectName("infoCarte");
    auto *carteIa = carte("IA · Détection de la saison", confiance);
    auto *ligneIa = new QHBoxLayout;
    ligneIa->setSpacing(24);
    auto *colIa = new QVBoxLayout;
    colIa->setSpacing(8);
    auto *resultatIa = new QLabel;
    resultatIa->setTextFormat(Qt::RichText);
    colIa->addWidget(resultatIa);
    auto *grilleIa = new QGridLayout;
    grilleIa->setHorizontalSpacing(10);
    grilleIa->setVerticalSpacing(6);
    QMap<QString, QProgressBar *> barresIa;
    QMap<QString, QLabel *> pctIa;
    for (int i = 0; i < SAISONS.size(); ++i) {
        auto *n = new QLabel(SAISONS[i].nom);
        n->setObjectName("libelle");
        n->setFixedWidth(80);
        auto *b = new QProgressBar;
        b->setRange(0, 100);
        b->setTextVisible(false);
        b->setFixedHeight(10);
        b->setStyleSheet(QString("QProgressBar { border:none; background:#F3EDE3; border-radius:5px; }"
                                 "QProgressBar::chunk { background:%1; border-radius:5px; }").arg(SAISONS[i].couleur));
        auto *v = new QLabel("0 %");
        v->setObjectName("libelle");
        v->setFixedWidth(46);
        v->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        grilleIa->addWidget(n, i, 0);
        grilleIa->addWidget(b, i, 1);
        grilleIa->addWidget(v, i, 2);
        barresIa[SAISONS[i].code] = b;
        pctIa[SAISONS[i].code] = v;
    }
    colIa->addLayout(grilleIa);
    auto *saisonChoix = new QComboBox;   // "Automatique" = on garde la proposition de l'IA
    saisonChoix->addItem("Automatique (IA)", QString());
    for (const Saison &sa : SAISONS)
        saisonChoix->addItem("Forcer : " + sa.nom, sa.code);
    colIa->addSpacing(4);
    colIa->addWidget(champ("Saison enregistrée", saisonChoix));
    auto *raisonsIa = new QLabel;
    raisonsIa->setObjectName("raisons");
    raisonsIa->setWordWrap(true);
    raisonsIa->setTextFormat(Qt::RichText);
    raisonsIa->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    raisonsIa->setMinimumWidth(150);
    ligneIa->addLayout(colIa, 3);
    ligneIa->addWidget(champ("Pourquoi cette saison ?", raisonsIa), 2);
    static_cast<QVBoxLayout *>(carteIa->layout())->addLayout(ligneIa);
    static_cast<QVBoxLayout *>(carteIa->layout())->addStretch();

    // Code couleur actuellement choisi (liste ou code hexadécimal tapé)
    auto codeChoisiActuel = [=]() {
        if (couleur->currentIndex() == iAutre) {
            const QColor c = lireCouleur(autreCode->text());
            return c.isValid() ? c.name() : QString();
        }
        return codeCouleur(couleur->currentText());
    };
    auto majIa = [=]() {
        const PredictionSaison pr = Produit::predireSaison(matiere->currentText(), tissu->currentText(),
                                                           categorie->currentText(), codeChoisiActuel(),
                                                           historique, id);
        *iaSaison = pr.saison;
        for (const Saison &sa : SAISONS) {
            const int v = qRound(pr.pourcentages.value(sa.code, 0));
            barresIa[sa.code]->setValue(v);
            pctIa[sa.code]->setText(QString("%1 %").arg(v));
        }
        if (pr.saison.isEmpty()) {
            resultatIa->setText("<span style='color:#4B6461; font-size:14px;'>Choisissez une matière ou un tissu "
                                "connus pour que l'IA propose une saison.</span>");
            confiance->clear();
            saisonChoix->setItemText(0, "Automatique (IA) : à définir");
        } else {
            QString couleurS = "#0F6F74";
            for (const Saison &sa : SAISONS)
                if (sa.code == pr.saison)
                    couleurS = sa.couleur;
            resultatIa->setText(QString("<span style='color:#4B6461; font-size:13px;'>Saison proposée</span><br>"
                                        "<span style='font-size:20px; font-weight:bold; color:%1;'>%2</span>")
                                    .arg(couleurS, Produit::nomSaison(pr.saison)));
            confiance->setText(QString("confiance %1 %").arg(qRound(pr.confiance)));
            saisonChoix->setItemText(0, "Automatique (IA) : " + Produit::nomSaison(pr.saison));
        }
        QStringList lignes;
        for (const QString &r : pr.raisons)
            lignes << "• " + r.toHtmlEscaped();
        raisonsIa->setText(lignes.join("<br>"));
    };
    connect(matiere, &QComboBox::currentTextChanged, page, majIa);
    connect(tissu, &QComboBox::currentTextChanged, page, majIa);
    connect(categorie, &QComboBox::currentTextChanged, page, majIa);
    connect(couleur, &QComboBox::currentIndexChanged, page, majIa);
    connect(autreCode, &QLineEdit::textChanged, page, majIa);
    majIa();

    // ---------- Carte 6 : couleurs disponibles (métier innovant : IA de recoloration) ----------
    // On enregistre UNE photo (dans la couleur choisie plus haut) ; pour chaque autre couleur,
    // l'IA recolore cette photo (Produit::recolorer). Les autres couleurs vont dans COULEURS_DISPO.
    auto nomChoisiActuel = [=]() {
        if (couleur->currentIndex() != iAutre)
            return couleur->currentText();
        const QColor c = lireCouleur(autreCode->text());
        const QString n = autreNom->text().trimmed();
        return !n.isEmpty() ? n : (c.isValid() ? nomProche(c) : QString("Autre"));
    };
    auto *badge = new QLabel("IA · une seule photo pour toutes les couleurs");
    badge->setObjectName("badgeIa");
    auto *carteCouleurs = carte("Couleurs disponibles", badge);
    auto *grandApercu = new QLabel;
    grandApercu->setObjectName("apercu");
    grandApercu->setFixedSize(176, 220);
    grandApercu->setAlignment(Qt::AlignCenter);
    grandApercu->setWordWrap(true);
    auto *legendeApercu = new QLabel;
    legendeApercu->setObjectName("libelle");
    legendeApercu->setAlignment(Qt::AlignCenter);
    legendeApercu->setFixedWidth(176);
    legendeApercu->setWordWrap(true);
    auto *colGrand = new QVBoxLayout;
    colGrand->setSpacing(8);
    colGrand->addWidget(grandApercu);
    colGrand->addWidget(legendeApercu);
    colGrand->addStretch();

    auto *explication = new QLabel("Ajoutez la photo de l'article dans une seule couleur, puis les autres couleurs "
                                   "du paquet : l'IA détoure l'article et le recolore en gardant les plis, les ombres "
                                   "et la texture du tissu. Cliquez sur une vignette pour l'agrandir.");
    explication->setObjectName("texte");
    explication->setWordWrap(true);
    auto *zoneRangee = new QVBoxLayout;   // la rangée de vignettes est reconstruite à chaque changement
    zoneRangee->setContentsMargins(0, 0, 0, 0);
    auto *detectee = new QLabel;
    detectee->setObjectName("libelle");
    detectee->setTextFormat(Qt::RichText);
    auto *btnDetectee = new QPushButton("Utiliser cette couleur");
    btnDetectee->setObjectName("secondaire");
    btnDetectee->setCursor(Qt::PointingHandCursor);
    auto *ligneDetectee = new QHBoxLayout;
    ligneDetectee->setSpacing(12);
    ligneDetectee->addWidget(detectee);
    ligneDetectee->addWidget(btnDetectee);
    ligneDetectee->addStretch();
    auto *colDroite = new QVBoxLayout;
    colDroite->setSpacing(14);
    colDroite->addWidget(explication);
    colDroite->addLayout(zoneRangee);
    colDroite->addLayout(ligneDetectee);
    colDroite->addStretch();
    auto *ligneCouleurs = new QHBoxLayout;
    ligneCouleurs->setSpacing(24);
    ligneCouleurs->addLayout(colGrand);
    ligneCouleurs->addLayout(colDroite, 1);
    corpsCarte(carteCouleurs)->addLayout(ligneCouleurs);

    // la rangée se reconstruit elle-même (clics) : pointeur faible pour ne pas se garder en mémoire
    const std::weak_ptr<std::function<void()>> majFaible = majCouleurs;
    auto relancer = [majFaible]() {
        if (auto f = majFaible.lock())
            (*f)();
    };
    *majCouleurs = [=]() {
        // couleur de la photo en premier, puis les couleurs ajoutées
        QString codePhoto = codeChoisiActuel();
        if (codePhoto.isEmpty())
            codePhoto = "#DCD2C1";
        QList<Produit::Couleur> liste = {{nomChoisiActuel(), codePhoto.toUpper()}};
        liste += *autres;
        *choisie = qBound(0, *choisie, int(liste.size()) - 1);

        while (QLayoutItem *it = zoneRangee->takeAt(0)) {   // ancienne rangée
            if (it->widget()) {
                it->widget()->hide();
                it->widget()->deleteLater();
            }
            delete it;
        }
        auto *ajouter = new QPushButton("+\nAjouter\nune couleur");
        ajouter->setObjectName("ajouterCouleur");
        ajouter->setCursor(Qt::PointingHandCursor);
        ajouter->setFixedSize(78, 96);
        ajouter->setEnabled(autres->size() < Produit::MAX_AUTRES_COULEURS);
        if (!ajouter->isEnabled())
            ajouter->setToolTip(QString("%1 autres couleurs au maximum").arg(Produit::MAX_AUTRES_COULEURS));
        connect(ajouter, &QPushButton::clicked, page, [=]() {
            Produit::Couleur c;
            if (!demanderCouleur(page, *apercuIa, c))
                return;
            const QString codePhotoActuel = codeChoisiActuel();
            bool doublon = c.second.compare(codePhotoActuel, Qt::CaseInsensitive) == 0;
            for (const Produit::Couleur &a : *autres)
                doublon = doublon || a.second.compare(c.second, Qt::CaseInsensitive) == 0;
            if (doublon) {
                Fenetre::information(page, "Couleur déjà présente", "Cette couleur est déjà dans la liste.");
                return;
            }
            autres->append(c);
            *choisie = int(autres->size());   // on montre tout de suite la nouvelle couleur
            relancer();
        });
        auto choisir = [=](int i) {
            *choisie = i;
            relancer();
        };
        auto retirer = [=](int i) {
            autres->removeAt(i - 1);
            if (i < stocks->size())
                stocks->removeAt(i);   // sa ligne dans « Stock et composition par couleur »
            if (*choisie >= i)
                --*choisie;
            relancer();
        };
        zoneRangee->addWidget(creerRangeeCouleurs(*apercuIa, liste, *choisie, 64, 80, choisir, retirer, ajouter));

        // grand aperçu de la vignette choisie
        const Produit::Couleur &c = liste[*choisie];
        if (apercuIa->aPhoto()) {
            grandApercu->setText(QString());
            grandApercu->setPixmap(apercuIa->vignette(c.second, *choisie == 0, 176, 220));
            legendeApercu->setText(*choisie == 0 ? "Photo d'origine · " + c.first
                                                 : "Recolorée par l'IA · " + c.first);
        } else {
            grandApercu->setPixmap(QPixmap());
            grandApercu->setText("Choisissez une photo :\nl'IA la montrera dans chaque couleur");
            legendeApercu->setText(c.first + " · " + c.second);
        }

        // couleur dominante détectée sur la photo (aide à choisir la "couleur sur la photo")
        const QColor d = apercuIa->photo.couleurDetectee;
        detectee->setVisible(d.isValid());
        btnDetectee->setVisible(d.isValid());
        if (d.isValid())
            detectee->setText(QString("Couleur détectée sur la photo : <span style='color:%1; font-size:16px;'>●</span>"
                                      " <b>%2</b> <span style='color:#5AA29B;'>%3</span>")
                                  .arg(d.name(), nomProche(d), d.name().toUpper()));

        // une ligne de stock par couleur (carte 3), la couleur choisie mise en avant
        (*majLignesStock)(liste);
    };
    connect(btnDetectee, &QPushButton::clicked, page, [=]() {
        const QColor d = apercuIa->photo.couleurDetectee;
        if (!d.isValid())
            return;
        couleur->setCurrentIndex(iAutre);
        autreNom->setText(nomProche(d));
        autreCode->setText(d.name().toUpper());
    });
    connect(couleur, &QComboBox::currentIndexChanged, page, [=]() { (*majCouleurs)(); });
    connect(autreCode, &QLineEdit::textChanged, page, [=]() { (*majCouleurs)(); });
    connect(autreNom, &QLineEdit::textChanged, page, [=]() { (*majCouleurs)(); });
    (*majCouleurs)();

    // Construit un Produit à partir des champs du formulaire
    auto construire = [=]() {
        QString nomCouleur = couleur->currentText();
        QString codeChoisi = codeCouleur(nomCouleur);
        if (couleur->currentIndex() == iAutre) {
            const QColor c = lireCouleur(autreCode->text());
            nomCouleur = autreNom->text().trimmed();
            if (nomCouleur.isEmpty())
                nomCouleur = nomProche(c);   // pas de nom tapé : on prend la couleur reconnue
            codeChoisi = c.name().toUpper();
        }
        // stock de chaque couleur, dans l'ordre de la rangée (couleur de la photo, puis les autres)
        QList<Produit::StockCouleur> stocksCouleurs;
        for (int i = 0; i < stocks->size(); ++i) {
            Produit::StockCouleur sc = (*stocks)[i];
            sc.code = i == 0 ? codeChoisi.toUpper()
                             : (i - 1 < autres->size() ? (*autres)[i - 1].second.toUpper() : sc.code);
            if (i > 0 && sc.code.compare(codeChoisi, Qt::CaseInsensitive) == 0)
                continue;   // même couleur que la photo : déjà comptée
            stocksCouleurs.append(sc);
        }
        const Produit::StockCouleur principal = stocksCouleurs.value(0);
        // Saison : celle forcée par l'utilisateur, sinon celle proposée par l'IA
        const QString forcee = saisonChoix->currentData().toString();
        const QString saison = forcee.isEmpty() ? *iaSaison : forcee;
        Produit p(0, nom->text().trimmed(), categorie->currentText().trimmed(),
                  matiere->currentText().trimmed(), nomCouleur, codeChoisi, principal.prixPiece,
                  principal.paquets, *chemin, fournisseur->currentData().toInt(),
                  description->toPlainText().trimmed(), principal.composition,
                  tissu->currentText().trimmed(), saison);
        // autres couleurs (sans répéter la couleur de la photo)
        QList<Produit::Couleur> dispo;
        for (const Produit::Couleur &c : *autres)
            if (c.second.compare(codeChoisi, Qt::CaseInsensitive) != 0)
                dispo.append(c);
        p.setAutresCouleurs(dispo);
        p.setStocksCouleurs(stocksCouleurs);   // PRIX, TAILLE = couleur de la photo ; QUANTITE = total
        p.setGenre(genre->currentData().toString());
        return p;
    };

    // Modification : on remplit les champs avec les valeurs actuelles (lues par la classe Produit)
    auto stockDepart = std::make_shared<int>(-1);
    if (id) {
        Produit actuel;
        QString err;
        if (!actuel.charger(id, &err)) {
            Fenetre::critical(this, "Erreur", "Impossible de lire ce paquet :\n" + err);
            fermerFormulaire();
            return;
        }
        *stockDepart = actuel.stockPaquets();
        nom->setText(actuel.nom());
        choisirDansListe(categorie, actuel.categorie());
        *genreTouche = !actuel.genreCalcule();   // genre enregistré : on le garde
        genre->setCurrentIndex(qMax(0, genre->findData(actuel.genre())));
        choisirDansListe(matiere, actuel.matiere());
        if (actuel.typeTissu().isEmpty())
            tissu->setCurrentIndex(-1);
        else
            choisirDansListe(tissu, actuel.typeTissu());
        int ic = -1;
        for (int i = 0; i < COULEURS.size(); ++i)
            if (COULEURS[i].first == actuel.couleur())
                ic = i;
        if (ic >= 0) {
            couleur->setCurrentIndex(ic);
        } else {
            couleur->setCurrentIndex(iAutre);
            autreNom->setText(actuel.couleur());
            autreCode->setText(actuel.couleurCode().isEmpty() ? "#" : actuel.couleurCode());
        }
        description->setPlainText(actuel.description());
        const int iF = fournisseur->findData(actuel.idFournisseur());
        fournisseur->setCurrentIndex(iF >= 0 ? iF : 0);
        *chemin = actuel.image();
        majApercu();
        *autres = actuel.autresCouleurs();
        // stock de chaque couleur ; ancienne donnée (un seul stock) : tout le stock sur la couleur de la photo
        stocks->clear();
        stocks->append(actuel.stockCouleur(actuel.codeAffiche()));
        for (const Produit::Couleur &c : *autres) {
            Produit::StockCouleur sc = actuel.stockCouleur(c.second);
            if (!actuel.stockParCouleur())
                sc.paquets = 0;
            stocks->append(sc);
        }
        signatureLignes->clear();   // lignes reconstruites avec ces valeurs
        apercuIa->charger(actuel.image());
        (*majCouleurs)();
        majIa();
        // Saison déjà enregistrée différente de l'IA : elle avait été forcée, on la garde
        if (!actuel.saisonCalculee() && actuel.saison() != *iaSaison) {
            const int iS = saisonChoix->findData(actuel.saison());
            saisonChoix->setCurrentIndex(iS >= 0 ? iS : 0);
        }
    }
    (*majTotaux)();

    // ---------- Actions ----------
    connect(btnNon, &QPushButton::clicked, this, [this]() { fermerFormulaire(); });

    // Enregistrer : contrôle de saisie (Produit::verifier) puis ajout ou modification dans Oracle
    connect(btnOk, &QPushButton::clicked, page, [=]() {
        if (couleur->currentIndex() == iAutre && !lireCouleur(autreCode->text()).isValid()) {
            Fenetre::warning(page, "Couleur incorrecte",
                                 "Tapez un code couleur valide (ex : #13878A) pour la nouvelle couleur.");
            return;
        }
        Produit p = construire();
        const QString probleme = p.verifier();
        if (!probleme.isEmpty()) {
            Fenetre::warning(page, "Saisie incorrecte", probleme);
            return;
        }
        if (!p.autresCouleurs().isEmpty() && !Produit::baseAvecCouleurs()
            && Fenetre::question(page, "Couleurs disponibles",
                                     "La colonne COULEURS_DISPO n'existe pas encore dans la base : seule la couleur "
                                     "de la photo sera enregistrée.\nExécutez sql/maj_sans_perte.sql "
                                     "pour garder les autres couleurs.\n\nEnregistrer quand même ?")
                   != QMessageBox::Yes)
            return;
        if (p.stocksCouleurs().size() > 1 && !Produit::baseAvecStockCouleurs()
            && Fenetre::question(page, "Stock par couleur",
                                     "La colonne STOCK_COULEURS n'existe pas encore dans la base : le stock enregistré "
                                     "sera le total de toutes les couleurs, avec le prix et la composition de la "
                                     "couleur de la photo.\nExécutez sql/maj_sans_perte.sql pour garder le stock de "
                                     "chaque couleur.\n\nEnregistrer quand même ?")
                   != QMessageBox::Yes)
            return;
        p.setId(id);
        p.setStockDepart(*stockDepart);
        QString err;
        const bool ok = (id == 0) ? p.ajouter(&err) : p.modifier(&err);
        if (ok) {
            // le stock de chaque couleur est-il bien dans la base ? (colonne STOCK_COULEURS)
            Produit relu;
            if (p.stocksCouleurs().size() > 1 && relu.charger(p.id()) && !relu.stockParCouleur())
                Fenetre::warning(page, "Stock par couleur",
                                     "L'article est enregistré, mais pas le stock de chaque couleur : la colonne "
                                     "STOCK_COULEURS est introuvable dans la table PRODUIT.\nExécutez "
                                     "sql/maj_sans_perte.sql (connecté avec projet2a), puis Modifier → Enregistrer.");
            fermerFormulaire();
            afficherProduits();
        } else {
            Fenetre::critical(page, "Erreur", "Enregistrement impossible :\n" + err);
        }
    });

    // ---------- Mise en page : bandeau, cartes (qui défilent), barre du bas ----------
    auto *contenu = new QWidget;
    auto *pile = new QVBoxLayout(contenu);
    pile->setContentsMargins(28, 20, 24, 20);
    pile->setSpacing(18);
    pile->addWidget(carteInfos);
    auto *ligneMilieu = new QHBoxLayout;
    ligneMilieu->setSpacing(18);
    ligneMilieu->addWidget(cartePhoto, 1);
    ligneMilieu->addWidget(carteIa, 1);
    pile->addLayout(ligneMilieu);
    pile->addWidget(carteCouleurs);
    pile->addWidget(carteCompo);
    pile->addStretch();

    QScrollArea *defile = creerDefilement(contenu);

    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(entete);
    principal->addWidget(defile, 1);
    principal->addWidget(barre);

    // Largeurs minimales réduites : le formulaire s'adapte aux petites fenêtres (1140 px)
    for (QComboBox *cb : page->findChildren<QComboBox *>()) {
        cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        cb->setMinimumContentsLength(8);
        cb->setMinimumWidth(110);
    }
    for (QLineEdit *le : page->findChildren<QLineEdit *>())
        if (!qobject_cast<QAbstractSpinBox *>(le->parentWidget()) && !qobject_cast<QComboBox *>(le->parentWidget()))
            le->setMinimumWidth(110);
    styleFusion(page);   // chiffres visibles dans les champs XS, S, M… sous Windows 11
    nom->setFocus();
}

// Page détaillée d'un article (clic sur une carte), même style que « Nouvel article » :
// bandeau, photo à gauche, cartes d'informations à droite, barre du bas avec le prix et les boutons
void MainWindow::detail(int id)
{
    if (m_pageForm)
        return;

    Produit p;
    QString err;
    if (!p.charger(id, &err)) {
        Fenetre::critical(this, "Erreur", "Impossible de lire ce paquet :\n" + err);
        return;
    }
    QFrame *page = ouvrirPage(true);

    QStringList sous = {p.categorie()};
    if (!p.matiere().isEmpty())
        sous << p.matiere();
    if (!p.typeTissu().isEmpty())
        sous << p.typeTissu();
    QFrame *entete = creerEntete(p.nom(), sous.join(" · "), QString("PRD-%1").arg(p.id(), 4, 10, QChar('0')));

    // ---------- Carte photo + couleurs disponibles ----------
    // Une seule photo est enregistrée ; les autres couleurs sont fabriquées par l'IA (Produit::recolorer).
    // Chaque couleur a son stock, son prix et sa composition : un clic sur une vignette les affiche.
    auto *badgeIa = new QLabel("Aperçu IA");
    badgeIa->setObjectName("badgeIa");
    badgeIa->setToolTip("Cette couleur n'a pas de photo : l'IA a recoloré la photo d'origine.");
    auto *cartePhoto = creerCarte("Photo", badgeIa);
    auto *photo = new QLabel;
    photo->setObjectName("photo");
    photo->setFixedSize(320, 400);
    photo->setAlignment(Qt::AlignCenter);
    corpsCarte(cartePhoto)->addWidget(photo, 0, Qt::AlignHCenter);

    auto apercu = std::make_shared<ApercuCouleurs>();
    apercu->charger(p.image());
    const QList<Produit::Couleur> couleurs = p.couleursDisponibles();
    auto choisie = std::make_shared<int>(0);   // couleur affichée

    auto *titreCouleurs = new QLabel(QString("COULEUR  <span style='color:#4B6461; font-weight:normal;'>"
                                             "· %1 disponible(s)</span>").arg(couleurs.size()));
    titreCouleurs->setObjectName("titreCouleurs");
    titreCouleurs->setTextFormat(Qt::RichText);
    auto *nomChoisi = new QLabel;
    nomChoisi->setObjectName("libelle");
    nomChoisi->setTextFormat(Qt::RichText);

    // ---------- Carte informations ----------
    auto valeur = [](const QString &texte) {
        auto *l = new QLabel(texte.isEmpty() ? QString("—") : texte);
        l->setObjectName("valeur");
        l->setTextFormat(Qt::RichText);
        l->setWordWrap(true);
        return l;
    };
    QString saison = "<span style='color:#4B6461;'>à définir</span>";
    for (const Saison &sa : SAISONS)
        if (sa.code == p.saison())
            saison = QString("<span style='color:%1;'>● %2</span>").arg(sa.couleur, sa.nom)
                     + (p.saisonCalculee() ? " <span style='color:#5AA29B; font-size:12px; font-weight:normal;'>"
                                             "(calculée par l'IA)</span>" : QString());
    // toutes les couleurs disponibles, la couleur de la photo en premier
    QStringList listeCouleurs;
    for (const Produit::Couleur &c : couleurs)
        listeCouleurs << QString("<span style='color:%1; font-size:18px;'>●</span>&nbsp;%2")
                             .arg(c.second.compare("#FFFDF8", Qt::CaseInsensitive) == 0 ? "#E4EFEA" : c.second,
                                  c.first.toHtmlEscaped().replace(' ', "&nbsp;"));
    const QString couleurHtml = listeCouleurs.join("&nbsp;&nbsp; ");
    const QString fournisseur = Produit::nomFournisseur(p.idFournisseur());
    auto *valeurStock = valeur(QString());   // changent avec la couleur choisie
    auto *valeurPrix = valeur(QString());

    auto *carteInfos = creerCarte("Informations générales");
    auto *grille = new QGridLayout;
    grille->setHorizontalSpacing(24);
    grille->setVerticalSpacing(14);
    const QList<QPair<QString, QWidget *>> infos = {
        {"Catégorie", valeur(p.categorie().toHtmlEscaped())}, {"Matière", valeur(p.matiere().toHtmlEscaped())},
        {"Type de tissu", valeur(p.typeTissu().toHtmlEscaped())}, {"Saison", valeur(saison)},
        {couleurs.size() > 1 ? "Couleurs disponibles" : "Couleur", valeur(couleurHtml)},
        {"Fournisseur", valeur(fournisseur.toHtmlEscaped())},
        {"Genre", valeur(p.genre() + (p.genreCalcule() ? " <span style='color:#5AA29B; font-size:12px; "
                                                         "font-weight:normal;'>(d'après la catégorie)</span>" : QString()))},
        {couleurs.size() > 1 ? "Paquets en stock (couleur choisie)" : "Paquets en stock", valeurStock},
        {"Prix d'une pièce", valeurPrix}};
    for (int i = 0; i < infos.size(); ++i)
        grille->addWidget(creerChamp(infos[i].first, infos[i].second), i / 2, i % 2);
    grille->setColumnStretch(0, 1);
    grille->setColumnStretch(1, 1);
    corpsCarte(carteInfos)->addLayout(grille);
    auto *description = new QLabel(p.description().isEmpty() ? QString("Aucune description.") : p.description());
    description->setObjectName("texte");
    description->setWordWrap(true);
    corpsCarte(carteInfos)->addWidget(creerChamp("Description", description));

    // ---------- Carte composition (de la couleur choisie) ----------
    auto *nbPieces = new QLabel;
    nbPieces->setObjectName("infoCarte");
    auto *carteCompo = creerCarte("Composition du paquet", nbPieces);
    auto *ligneTailles = new QHBoxLayout;
    ligneTailles->setSpacing(10);
    QMap<QString, QLabel *> casesTailles;
    for (const QString &t : Produit::TAILLES) {
        auto *caseTaille = new QLabel;
        caseTaille->setObjectName("caseTaille");
        caseTaille->setAlignment(Qt::AlignCenter);
        caseTaille->setMinimumSize(56, 54);
        ligneTailles->addWidget(caseTaille, 1);
        casesTailles[t] = caseTaille;
    }
    corpsCarte(carteCompo)->addLayout(ligneTailles);

    // ---------- Carte stock par couleur (toutes les couleurs d'un coup d'œil) ----------
    QFrame *carteStocks = nullptr;
    QList<QLabel *> casesStocks;   // une case par couleur, la couleur affichée est encadrée
    if (couleurs.size() > 1) {
        auto *total = new QLabel(QString("%1 paquet(s) au total").arg(p.stockPaquets()));
        total->setObjectName("infoCarte");
        carteStocks = creerCarte("Stock par couleur", total);
        auto *ligneStocks = new QHBoxLayout;
        ligneStocks->setSpacing(10);
        for (const Produit::Couleur &c : couleurs) {
            const Produit::StockCouleur sc = p.stockCouleur(c.second);
            const QString pastille = c.second.compare("#FFFDF8", Qt::CaseInsensitive) == 0 ? "#E4EFEA" : c.second;
            auto *caseStock = new QLabel(
                QString("<div style='font-size:12px;'><span style='color:%1; font-size:15px;'>●</span> %2</div>"
                        "<div style='font-size:16px; font-weight:bold; color:%3;'>%4</div>")
                    .arg(pastille, c.first.toHtmlEscaped(), sc.paquets == 0 ? "#B4432F" : "#0F6F74",
                         sc.paquets == 0 ? QString("Rupture") : QString::number(sc.paquets)));
            caseStock->setObjectName("caseTaille");
            caseStock->setAlignment(Qt::AlignCenter);
            caseStock->setMinimumSize(56, 54);
            ligneStocks->addWidget(caseStock, 1);
            casesStocks << caseStock;
        }
        corpsCarte(carteStocks)->addLayout(ligneStocks);
        if (!p.stockParCouleur()) {
            // deux causes possibles : la colonne n'existe pas dans Oracle, ou l'article n'a pas encore été
            // réenregistré depuis que le stock se saisit par couleur
            auto *note = new QLabel(Produit::baseAvecStockCouleurs()
                                        ? "Stock commun à toutes les couleurs : cet article n'a pas encore été enregistré "
                                          "avec le stock de chaque couleur. Cliquez sur « Modifier », vérifiez le stock et "
                                          "le prix de chaque couleur, puis « Enregistrer »."
                                        : "La colonne STOCK_COULEURS n'existe pas dans la table PRODUIT : exécutez "
                                          "sql/maj_sans_perte.sql dans SQL Developer, puis « Modifier » → « Enregistrer ».");
            note->setObjectName("libelle");
            note->setWordWrap(true);
            corpsCarte(carteStocks)->addWidget(note);
        }
    }

    auto *droite = new QVBoxLayout;
    droite->setSpacing(18);
    droite->addWidget(carteInfos);
    droite->addWidget(carteCompo);
    if (carteStocks)
        droite->addWidget(carteStocks);
    droite->addStretch();

    auto *contenu = new QWidget;
    auto *ligne = new QHBoxLayout(contenu);
    ligne->setContentsMargins(28, 20, 24, 20);
    ligne->setSpacing(18);
    ligne->addWidget(cartePhoto, 0, Qt::AlignTop);
    ligne->addLayout(droite, 1);

    // ---------- Barre du bas : prix du paquet + boutons ----------
    auto *prixPaquet = new QLabel;
    auto *btnRetour = creerBouton("←  Retour", "annulerBas");
    auto *btnFacture = creerBouton("Faire un devis", "annulerBas");
    btnFacture->setToolTip("Devis pour un client (cette couleur sur la 1re ligne) : remise, PDF avec le cachet, "
                           "envoi par e-mail avec Confirmer / Refuser");
    // « Demande de production » et « Passer une commande » retirés : tout passe par le devis
    // (devis -> commande -> Fabriquer -> bon de commande -> bon de livraison -> facture, onglet Ventes)
    auto *btnSuppr = creerBouton("Supprimer", "dangerBas");
    auto *btnModif = creerBouton("✎  Modifier", "enregistrerBas");
    // Métier innovant : essayage IA (corps généré sans visage, tenue de base, toute la collection)
    auto *btnEssayage = creerBouton("Essayage", "annulerBas");
    btnEssayage->setToolTip("L'IA génère un corps (Femme / Homme, à votre taille) qui porte cet article ; "
                            "essayez ensuite toute la collection sur ce même corps");
    btnFacture->setVisible(Droits::peut("commande", Droits::Modifier));
    btnSuppr->setVisible(Droits::peut("produit", Droits::Supprimer));
    btnModif->setVisible(Droits::peut("produit", Droits::Modifier));
    if (page->width() < 1100)   // fenêtre à sa taille minimale : boutons plus serrés
        for (QPushButton *b : {btnRetour, btnFacture, btnSuppr, btnModif, btnEssayage})
            b->setStyleSheet("padding:0 12px; font-size:13px;");

    // Affiche une couleur : photo, nom, stock, prix et composition de cette couleur
    auto montrer = [=](int i) {
        *choisie = i;
        const Produit::Couleur &c = couleurs[i];
        if (apercu->aPhoto())
            photo->setPixmap(apercu->photoUnie(c.second, i == 0, 320, 400, 14));
        else
            photo->setPixmap(QPixmap(":/icons/placeholder.png").scaledToHeight(110, Qt::SmoothTransformation));
        badgeIa->setVisible(i > 0 && apercu->aPhoto());
        const QString pastille = c.second.compare("#FFFDF8", Qt::CaseInsensitive) == 0 ? "#E4EFEA" : c.second;
        nomChoisi->setText(QString("<span style='color:%1; font-size:16px;'>●</span> <b>%2</b> "
                                   "<span style='color:#5AA29B;'>%3</span>")
                               .arg(pastille, c.first.toHtmlEscaped(), c.second.toUpper()));

        const Produit v = p.pourCouleur(c);
        QString stock = v.stockPaquets() == 0 ? QString("<span style='color:#B4432F;'>Rupture de stock</span>")
                                              : QString("%1 paquet(s)").arg(v.stockPaquets());
        if (couleurs.size() > 1)
            stock += p.stockParCouleur()
                         ? QString(" <span style='color:#5AA29B; font-size:12px; font-weight:normal;'>"
                                   "· %1 au total</span>").arg(p.stockPaquets())
                         : QString(" <span style='color:#5AA29B; font-size:12px; font-weight:normal;'>"
                                   "· stock commun</span>");
        valeurStock->setText(stock);
        valeurPrix->setText(QLocale(QLocale::French).toString(double(v.prixPiece()), 'f', 3) + " DT");
        const QMap<QString, int> compo = v.composition();
        for (const QString &t : Produit::TAILLES)
            casesTailles[t]->setText(QString("<div style='color:#4B6461; font-size:11px; font-weight:bold;'>%1</div>"
                                             "<div style='font-size:16px; font-weight:bold;'>%2</div>")
                                         .arg(t).arg(compo.value(t, 0)));
        nbPieces->setText(QString("%1 pièce(s) par paquet").arg(v.totalPieces()));
        prixPaquet->setText(QLocale(QLocale::French).toString(double(v.prixPaquet()), 'f', 3) + " DT");
        for (int k = 0; k < casesStocks.size(); ++k) {
            casesStocks[k]->setObjectName(k == i ? "caseChoisie" : "caseTaille");
            casesStocks[k]->style()->unpolish(casesStocks[k]);   // la feuille de style suit le nouveau nom
            casesStocks[k]->style()->polish(casesStocks[k]);
        }
    };
    corpsCarte(cartePhoto)->addSpacing(4);
    corpsCarte(cartePhoto)->addWidget(titreCouleurs);
    corpsCarte(cartePhoto)->addWidget(creerRangeeCouleurs(*apercu, couleurs, 0, 54, 68, montrer));
    corpsCarte(cartePhoto)->addWidget(nomChoisi);
    corpsCarte(cartePhoto)->addStretch();
    montrer(0);

    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(entete);
    principal->addWidget(creerDefilement(contenu), 1);
    principal->addWidget(creerBarreBas("PRIX DU PAQUET", prixPaquet,
                                       {btnRetour, btnFacture, btnSuppr, btnEssayage, btnModif}));

    connect(btnRetour, &QPushButton::clicked, this, [this]() { fermerFormulaire(); });
    // facture pro forma et demande de production : pour la couleur affichée
#ifdef AVEC_COMMANDE
    connect(btnFacture, &QPushButton::clicked, this, [this, p, choisie, couleurs]() {
        editerDevis(QString(), p.id(), couleurs.value(*choisie).second);   // devis : remplace la facture pro forma
    });
#else
    btnFacture->hide();   // module Produit seul : pas de devis
#endif
    connect(btnModif, &QPushButton::clicked, this, [this, id]() {
        fermerFormulaire();
        formulaire(id);
    });
    connect(btnEssayage, &QPushButton::clicked, this, [this, id, choisie, couleurs]() {
        ouvrirEssayage(id, couleurs.value(*choisie).second);
    });
    connect(btnSuppr, &QPushButton::clicked, this, [this, id, p]() {
        if (!Droits::exiger(this, "produit", Droits::Supprimer)) return;
        if (!Confirmation::supprimer(this, "l'article", p.nom())) return;
        QString e;
        if (Produit().supprimer(id, &e)) {
            fermerFormulaire();
            afficherProduits();
        } else {
            Fenetre::critical(this, "Erreur", "Suppression impossible :\n" + e);
        }
    });
}

// Fenêtre d'essayage IA (produit/essayageinterface.cpp) ; à la fermeture : devis ou fiche de l'article choisi
void MainWindow::ouvrirEssayage(int idProduit, const QString &couleurCode)
{
    const EssayageUi::Resultat r = EssayageUi::ouvrir(this, idProduit, couleurCode);
#ifdef AVEC_COMMANDE
    if (r.action == EssayageUi::Resultat::Devis) {
        editerDevis(QString(), r.idProduit, r.couleurCode);
    } else
#endif
    if (r.action == EssayageUi::Resultat::Fiche) {
        if (m_pageForm)
            fermerFormulaire();
        detail(r.idProduit);
    }
}

void MainWindow::supprimer(int id)
{
    if (!Droits::exiger(this, "produit", Droits::Supprimer)) return;
    QString nom = QString("Article n° %1").arg(id);
    {
        QSqlQuery q;
        q.prepare("SELECT NOM FROM PRODUIT WHERE ID_PRODUIT = ?");
        q.addBindValue(id);
        if (q.exec() && q.next()) nom = q.value(0).toString();
    }
    if (!Confirmation::supprimer(this, "l'article", nom)) return;
    QString err;
    if (Produit().supprimer(id, &err))
        afficherProduits();
    else
        Fenetre::critical(this, "Erreur", "Suppression impossible :\n" + err);
}
// ---------- Métier : tendances de vente (panneau de droite) ----------
// Les chiffres viennent des commandes : table CONTENIR (quel produit, combien) reliée à PRODUIT.
// Trois anneaux en pourcentages (part de chaque article / matière / couleur dans les pièces vendues),
// dessinés comme « Répartition des commandes » ; le reste du classement est regroupé dans « Autres ».
void MainWindow::afficherTendances()
{
    const Produit::Tendances t = Produit::tendances();

    if (m_anneauxTendance[0]) {
        m_anneauxTendance[0]->setDonnees(t.articles, false, 5);
        m_anneauxTendance[1]->setDonnees(t.matieres, false, 4);
        m_anneauxTendance[2]->setDonnees(t.couleurs, true, 4);   // pastilles = vraies couleurs vendues
        const QString vide = t.erreur.isEmpty() ? "Aucune vente pour le moment" : "Ventes indisponibles";
        for (auto *anneau : m_anneauxTendance)
            anneau->setMessageVide(vide);
    }

    if (!t.erreur.isEmpty()) {
        ui->trendSous->setText("Ventes indisponibles (lecture des commandes impossible)");
        ui->trendSous->setToolTip(t.erreur);
    } else if (t.totalPieces == 0) {
        ui->trendSous->setText("Aucune vente enregistrée dans les commandes");
        ui->trendSous->setToolTip("Les ventes sont lues dans CONTENIR (ou COMMANDE.PRODUITS).\n"
                                  "Pour tester : exécutez sql/darsan3a_base.sql dans SQL Developer.");
    } else {
        ui->trendSous->setText(QString("D'après %1 commande(s) · %2 pièce(s) vendue(s)")
                                   .arg(t.commandes).arg(t.totalPieces));
        ui->trendSous->setToolTip("Source : " + (t.source == "CONTENIR" ? QString("table CONTENIR")
                                                                          : QString("colonne COMMANDE.PRODUITS")));
    }
}

// ---------- Métier : impression du catalogue ----------
void MainWindow::on_btnPdf_clicked()
{
    imprimerCatalogue();
}

// Page "Imprimer le catalogue" (dans la fenêtre, à la place du catalogue)
void MainWindow::imprimerCatalogue()
{
    if (m_pageForm)
        return;
    QFrame *page = ouvrirPage(true);

    // Contenu : la liste est relue dans Oracle à chaque aperçu, donc un article ajouté ou supprimé
    // apparaît / disparaît tout de suite du catalogue imprimé
    auto *contenu = new QComboBox;
    contenu->addItem("Articles affichés (filtres actuels)");
    contenu->addItem("Tout le catalogue");
    contenu->addItem("Articles disponibles (en stock)");

    QString titreSaison;   // pastille de saison choisie -> "Catalogue Été"
    QPushButton *chips[] = {ui->chip2, ui->chip3, ui->chip4, ui->chip5};
    for (int i = 0; i < 4; ++i)
        if (chips[i]->isChecked())
            titreSaison = "Catalogue " + SAISONS[i].nom;

    auto creer = [this, contenu, titreSaison](QString *resume) -> std::shared_ptr<DocumentImprimable> {
        QString erreur;
        const QList<Produit> tous = Produit::lister(&erreur);
        QList<Produit> liste;
        const int choix = contenu->currentIndex();
        if (choix == 0) {
            liste = filtrerEtTrier(tous);
        } else {
            for (const Produit &p : tous)
                if (choix == 1 || p.stockPaquets() > 0)
                    liste.append(p);
            std::stable_sort(liste.begin(), liste.end(), [](const Produit &a, const Produit &b) {
                return QString::localeAwareCompare(a.nom(), b.nom()) < 0;
            });
        }
        if (choix != 0 || ui->comboTri->currentIndex() == 0)   // rangés par saison
            Produit::trierParSaison(liste);
        QString titre = choix == 0 ? titreSaison : QString();
        if (choix == 2)
            titre = "Catalogue disponible";
        auto doc = std::make_shared<CatalogueImprimable>(liste, titre);
        if (!erreur.isEmpty())
            *resume = "<span style='color:#B4432F;'>Lecture des produits impossible :<br>"
                      + erreur.toHtmlEscaped() + "</span>";
        else
            *resume = QString("<b>%1 paquet(s)</b> · %2 page(s) A4<br>Photos, saisons, compositions et prix.")
                          .arg(liste.size()).arg(doc->nombrePages());
        return doc;
    };

    auto rafraichir = pageImpression(page, "Imprimer le catalogue",
                                     "Aperçu du catalogue, nombre d'exemplaires et format : PDF, PNG ou imprimante.",
                                     QString("%1 paquet(s)").arg(Produit::lister().size()),
                                     {creerChamp("Contenu", contenu)}, creer,
                                     "catalogue_dar_el_san3aa", [this]() { fermerFormulaire(); });
    connect(contenu, &QComboBox::currentIndexChanged, page, rafraichir);
}

#ifdef AVEC_COMMANDE   // pro forma / passer commande : avec le module Commande

#endif // AVEC_COMMANDE
//  DEVIS, ONGLET VENTES, FABRIQUER, FACTURE, LIEN TÉLÉPHONE
using namespace ProduitInterface;

static constexpr double PI_DEVIS = 3.14159265358979323846;

//  1. DESSIN
namespace {

QString dt3(double v) { return QLocale(QLocale::French).toString(v, 'f', 3); }   // 1 140,000

QString compoLisible(const QMap<QString, int> &c, const QString &sep = "  ")
{
    QStringList l;
    for (const QString &t : Produit::TAILLES)
        if (c.value(t, 0) > 0) l << QString("%1 %2").arg(t).arg(c.value(t));
    return l.join(sep);
}

QString pastille(const QString &code)   // le blanc reste visible sur fond blanc
{
    return code.compare("#FFFDF8", Qt::CaseInsensitive) == 0 ? QString("#E4EFEA") : code;
}

bool mailValide(const QString &m)
{
    static const QRegularExpression re("^[^@\\s]+@[^@\\s]+\\.[^@\\s]+$");
    return re.match(m.trimmed()).hasMatch();
}

#ifdef AVEC_COMMANDE
QString remiseTexte(const Devis &d)
{
    if (d.montantRemise() <= 0) return QString();
    if (d.remiseEnPourcent)
        return QString("Remise %1 %").arg(QLocale(QLocale::French).toString(d.remise, 'f', d.remise == std::floor(d.remise) ? 0 : 2));
    return "Remise";
}
#endif

// Cadre arrondi avec un titre et des lignes (émetteur / client)
void cadreTexte(QPainter &p, const QRectF &r, const QString &titre, const QStringList &lignes, bool premiereEnGras)
{
    using namespace dessin;
    QPainterPath f;
    f.addRoundedRect(r, 14, 14);
    p.fillPath(f, FOND);
    p.setPen(QPen(BORD, 2));
    p.drawPath(f);
    p.setPen(TEAL);
    p.setFont(police(17, true));
    Langue::drawText(p, QRectF(r.left() + 22, r.top() + 12, r.width() - 44, 26), Qt::AlignLeft | Qt::AlignVCenter, titre);
    for (int i = 0; i < lignes.size(); ++i) {
        p.setPen(i == 0 && premiereEnGras ? QColor("#0F6F74") : TEXTE);
        p.setFont(police(i == 0 && premiereEnGras ? 21 : 18, i == 0 && premiereEnGras));
        Langue::drawText(p, QRectF(r.left() + 22, r.top() + 44 + i * 28, r.width() - 44, 28), Qt::AlignLeft | Qt::AlignVCenter,
                   couper(p, lignes[i], r.width() - 44));
    }
}

void enTete(QPainter &p, const QString &titre, const QString &ligne2, const QString &ligne3)
{
    using namespace dessin;
    const int L = DocumentImprimable::LARGEUR;
    QLinearGradient degrade(0, 0, L, 0);
    degrade.setColorAt(0, TEAL);
    degrade.setColorAt(1, TEAL_CLAIR);
    p.fillRect(QRect(0, 0, L, 220), degrade);
    p.fillRect(QRect(0, 220, L, 8), ORANGE);
    QPixmap logo(":/icons/logo_blanc.png");
    if (!logo.isNull()) p.drawPixmap(QRectF(56, 22, 226, 176), logo, QRectF(logo.rect()));
    p.setPen(Qt::white);
    p.setFont(police(54, true));
    Langue::drawText(p, QRectF(320, 40, L - 380, 70), Qt::AlignLeft | Qt::AlignVCenter, titre);
    p.setFont(police(22));
    Langue::drawText(p, QRectF(320, 112, L - 380, 34), Qt::AlignLeft | Qt::AlignVCenter, ligne2);
    p.setFont(police(19));
    p.setPen(QColor(255, 255, 255, 215));
    Langue::drawText(p, QRectF(320, 150, L - 380, 30), Qt::AlignLeft | Qt::AlignVCenter, ligne3);
}

void piedDePage(QPainter &p, const QString &texte, int page, int pages)
{
    using namespace dessin;
    const int L = DocumentImprimable::LARGEUR, H = DocumentImprimable::HAUTEUR;
    const qreal marge = 60;
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(marge, H - 92), QPointF(L - marge, H - 92));
    p.setFont(police(16));
    p.setPen(GRIS);
    Langue::drawText(p, QRectF(marge, H - 88, L - 2 * marge - 200, 30), Qt::AlignLeft | Qt::AlignVCenter, texte);
    Langue::drawText(p, QRectF(marge, H - 58, 700, 30), Qt::AlignLeft | Qt::AlignVCenter, "Dar el san3aa — Connecter • Produire • Réussir");
    Langue::drawText(p, QRectF(L - marge - 300, H - 58, 300, 30), Qt::AlignRight | Qt::AlignVCenter,
               QString("Page %1 / %2").arg(page + 1).arg(pages));
}

} // namespace

namespace DevisUi {

void dessinerCachet(QPainter &p, const QPointF &centre, qreal rayon, const QString &mot, const QDateTime &quand,
                    qreal angle)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(centre);
    p.rotate(angle);
    const QColor encre(28, 74, 156, 215);                 // bleu de tampon
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(encre, rayon * 0.045));
    p.drawEllipse(QPointF(0, 0), rayon, rayon);
    p.setPen(QPen(encre, rayon * 0.018));
    p.drawEllipse(QPointF(0, 0), rayon * 0.80, rayon * 0.80);
    p.drawEllipse(QPointF(0, 0), rayon * 0.93, rayon * 0.93);

    // texte autour, lettre par lettre (en haut et en bas)
    auto texteEnArc = [&](const QString &texte, qreal milieuDeg, bool enHaut) {
        QFont f("Segoe UI");
        f.setPixelSize(qRound(rayon * (enHaut ? 0.15 : 0.115)));
        f.setBold(true);
        f.setLetterSpacing(QFont::AbsoluteSpacing, rayon * 0.01);
        p.setFont(f);
        const QFontMetricsF fm(f);
        const qreal r = rayon * 0.865;
        const qreal total = fm.horizontalAdvance(texte);
        qreal deg = milieuDeg - (enHaut ? 1 : -1) * (total / r) * 180.0 / PI_DEVIS / 2.0;
        for (const QChar ch : texte) {
            const qreal l = fm.horizontalAdvance(ch);
            const qreal pas = (l / r) * 180.0 / PI_DEVIS;
            const qreal milieu = deg + (enHaut ? 1 : -1) * pas / 2.0;
            p.save();
            p.rotate(milieu);
            p.translate(0, -r);                       // sur le cercle, à l'angle « milieu » (0 = en haut)
            if (!enHaut) p.rotate(180);               // en bas : lettres remises à l'endroit
            Langue::drawText(p, QRectF(-l / 2, -fm.height() / 2, l, fm.height()), Qt::AlignCenter, QString(ch));
            p.restore();
            deg += (enHaut ? 1 : -1) * pas;
        }
    };
    p.setPen(encre);
    texteEnArc("DAR EL SAN3AA", 0, true);
    texteEnArc("ATELIER DE CONFECTION", 180, false);
    // étoiles à gauche et à droite
    QFont fe("Segoe UI");
    fe.setPixelSize(qRound(rayon * 0.12));
    p.setFont(fe);
    Langue::drawText(p, QRectF(-rayon * 0.93, -rayon * 0.08, rayon * 0.13, rayon * 0.16), Qt::AlignCenter, "•");
    Langue::drawText(p, QRectF(rayon * 0.80, -rayon * 0.08, rayon * 0.13, rayon * 0.16), Qt::AlignCenter, "•");

    // centre : mot, date, heure
    QFont f1("Segoe UI");
    f1.setPixelSize(qRound(rayon * 0.24));
    f1.setBold(true);
    p.setFont(f1);
    Langue::drawText(p, QRectF(-rayon * 0.75, -rayon * 0.44, rayon * 1.5, rayon * 0.32), Qt::AlignCenter, mot);
    p.setPen(QPen(encre, rayon * 0.015));
    p.drawLine(QPointF(-rayon * 0.55, -rayon * 0.10), QPointF(rayon * 0.55, -rayon * 0.10));
    QFont f2("Segoe UI");
    f2.setPixelSize(qRound(rayon * 0.17));
    f2.setBold(true);
    p.setFont(f2);
    Langue::drawText(p, QRectF(-rayon * 0.75, -rayon * 0.06, rayon * 1.5, rayon * 0.24), Qt::AlignCenter, quand.toString("dd/MM/yyyy"));
    QFont f3("Segoe UI");
    f3.setPixelSize(qRound(rayon * 0.15));
    p.setFont(f3);
    Langue::drawText(p, QRectF(-rayon * 0.75, rayon * 0.20, rayon * 1.5, rayon * 0.22), Qt::AlignCenter, quand.toString("HH:mm"));
    p.restore();
}

QImage photoCouleur(int idProduit, const QString &couleurCode)
{
    static QHash<int, Produit> produits;
    static QHash<int, PhotoIa> photos;
    static QHash<QString, QImage> recolorees;
    const QString cle = QString("%1%2").arg(idProduit).arg(couleurCode.toUpper());
    if (recolorees.contains(cle)) return recolorees.value(cle);
    if (!produits.contains(idProduit)) {
        Produit p;
        p.charger(idProduit);
        produits.insert(idProduit, p);
    }
    const Produit &p = produits[idProduit];
    QImage original(ProduitInterface::cheminImage(p.image()));
    QImage resultat = original;
    if (!original.isNull()) {
        if (!photos.contains(idProduit)) photos.insert(idProduit, Produit::preparerPhoto(original, 600));
        const PhotoIa &ia = photos[idProduit];
        if (ia.estValide()) {
            const bool autre = !couleurCode.isEmpty() && QColor(couleurCode).isValid()
                               && couleurCode.compare(p.codeAffiche(), Qt::CaseInsensitive) != 0;
            // article sans fond (même rendu que les cartes Produits), recoloré si une autre couleur est demandée
            resultat = ProduitInterface::recadrerSurArticle(
                ProduitInterface::sansFond(ia, autre ? Produit::recolorer(ia, QColor(couleurCode)) : ia.image));
        }
    }
    recolorees.insert(cle, resultat);
    return resultat;
}

QString dossierDocuments(const QString &sousDossier)
{
    const QString d = QCoreApplication::applicationDirPath() + "/" + sousDossier;
    QDir().mkpath(d);
    return d;
}

// ---------- Icônes dessinées (thème de l'application) : boutons de l'application et e-mails ----------
QPixmap icone(const QString &nom, const QColor &couleur, int taille)
{
    QPixmap pm(taille, taille);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(taille / 24.0, taille / 24.0);              // dessin dans un carré de 24 x 24
    QPen trait(couleur, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(trait);
    p.setBrush(Qt::NoBrush);
    if (nom == "ok") {
        p.drawPolyline(QPolygonF({QPointF(4, 12.5), QPointF(9.5, 18), QPointF(20, 6.5)}));
    } else if (nom == "non") {
        p.drawLine(QPointF(6, 6), QPointF(18, 18));
        p.drawLine(QPointF(18, 6), QPointF(6, 18));
    } else if (nom == "mail") {
        p.drawRoundedRect(QRectF(3, 5.5, 18, 13), 2.5, 2.5);
        p.drawPolyline(QPolygonF({QPointF(4, 7), QPointF(12, 13), QPointF(20, 7)}));
    } else if (nom == "doc" || nom == "facture") {
        QPainterPath f;
        f.moveTo(6, 3); f.lineTo(14, 3); f.lineTo(19, 8); f.lineTo(19, 21); f.lineTo(6, 21); f.closeSubpath();
        p.drawPath(f);
        p.drawPolyline(QPolygonF({QPointF(14, 3), QPointF(14, 8), QPointF(19, 8)}));
        if (nom == "facture") {
            p.drawPolyline(QPolygonF({QPointF(9, 15), QPointF(11.5, 17.5), QPointF(16, 12.5)}));
        } else {
            p.drawLine(QPointF(9, 12.5), QPointF(16, 12.5));
            p.drawLine(QPointF(9, 16.5), QPointF(14, 16.5));
        }
    } else if (nom == "camion") {
        p.drawRect(QRectF(2.5, 6.5, 11, 9.5));
        QPainterPath c;
        c.moveTo(13.5, 9.5); c.lineTo(18, 9.5); c.lineTo(21.5, 13); c.lineTo(21.5, 16); c.lineTo(13.5, 16);
        p.drawPath(c);
        p.setBrush(couleur);
        p.drawEllipse(QPointF(7, 18), 1.9, 1.9);
        p.drawEllipse(QPointF(17.5, 18), 1.9, 1.9);
    } else if (nom == "fabriquer") {                    // roue dentée
        p.drawEllipse(QPointF(12, 12), 3, 3);
        p.drawEllipse(QPointF(12, 12), 6.5, 6.5);
        for (int i = 0; i < 8; ++i) {
            p.save();
            p.translate(12, 12);
            p.rotate(i * 45);
            p.drawLine(QPointF(0, -6.5), QPointF(0, -9.5));
            p.restore();
        }
    } else if (nom == "lien") {                          // flèche « ouvrir »
        p.drawLine(QPointF(5, 12), QPointF(19, 12));
        p.drawPolyline(QPolygonF({QPointF(13, 6), QPointF(19, 12), QPointF(13, 18)}));
    } else if (nom == "utilisateur") {
        p.drawEllipse(QPointF(12, 8), 4, 4);
        p.drawArc(QRectF(4, 14, 16, 14), 0, 180 * 16);
    } else if (nom == "epingle") {                       // lieu sur la carte
        QPainterPath e;
        e.moveTo(12, 21.5); e.cubicTo(3.5, 13.5, 5, 3, 12, 3); e.cubicTo(19, 3, 20.5, 13.5, 12, 21.5);
        p.drawPath(e);
        p.drawEllipse(QPointF(12, 9.5), 1.6, 1.6);
    } else if (nom == "itineraire") {                    // flèche de navigation
        p.setBrush(couleur);
        p.drawPolygon(QPolygonF({QPointF(20.5, 3.5), QPointF(13.5, 20.5), QPointF(11, 13), QPointF(3.5, 10.5)}));
    } else if (nom == "colis") {
        p.drawPolygon(QPolygonF({QPointF(12, 2.8), QPointF(20.5, 7.5), QPointF(20.5, 16.5), QPointF(12, 21.2), QPointF(3.5, 16.5), QPointF(3.5, 7.5)}));
        p.drawPolyline(QPolygonF({QPointF(3.5, 7.5), QPointF(12, 12), QPointF(20.5, 7.5)}));
        p.drawLine(QPointF(12, 12), QPointF(12, 21));
    } else if (nom == "panier") {
        p.drawPolyline(QPolygonF({QPointF(2.5, 4), QPointF(5.5, 4), QPointF(8, 15), QPointF(18.5, 15), QPointF(20.8, 7.5), QPointF(6.4, 7.5)}));
        p.setBrush(couleur);
        p.drawEllipse(QPointF(9.5, 19.5), 1.1, 1.1);
        p.drawEllipse(QPointF(17, 19.5), 1.1, 1.1);
    } else if (nom == "telephone") {
        p.drawRoundedRect(QRectF(7, 2.5, 10, 19), 2.5, 2.5);
        p.drawLine(QPointF(11, 18.5), QPointF(13, 18.5));
    } else if (nom == "sortie") {                        // déconnexion : porte + flèche vers la sortie
        p.drawPolyline(QPolygonF({QPointF(13, 4), QPointF(5, 4), QPointF(5, 20), QPointF(13, 20)}));
        p.drawLine(QPointF(10, 12), QPointF(21, 12));
        p.drawPolyline(QPolygonF({QPointF(17, 8), QPointF(21, 12), QPointF(17, 16)}));
    } else if (nom == "historique") {                    // horloge avec flèche de retour
        QPainterPath arc;
        arc.arcMoveTo(QRectF(3.5, 3.5, 17, 17), 160);
        arc.arcTo(QRectF(3.5, 3.5, 17, 17), 160, -320);
        p.drawPath(arc);
        p.drawPolyline(QPolygonF({QPointF(2.5, 7.5), QPointF(4.2, 11), QPointF(7.8, 9.6)}));
        p.drawPolyline(QPolygonF({QPointF(12, 7.5), QPointF(12, 12), QPointF(15, 14)}));
    } else if (nom == "imprimer") {
        p.drawRect(QRectF(7, 3, 10, 5));
        p.drawRoundedRect(QRectF(3, 8, 18, 9), 2, 2);
        p.drawRect(QRectF(7, 14, 10, 7));
    }
    return pm;
}

QIcon iconeQt(const QString &nom, const QString &couleur)
{
    return QIcon(icone(nom, QColor(couleur), 48));
}

// icônes des e-mails (PNG dans le dossier icones/), envoyées DANS l'e-mail (« cid: ») : pas d'émoji
QStringList iconesMail()
{
    struct I { const char *cid, *nom, *couleur; };
    static const I icones[] = {{"ic_doc", "doc", "#FFFDF8"},    {"ic_ok", "ok", "#FFFDF8"},
                               {"ic_non", "non", "#B4432F"},    {"ic_lien", "lien", "#FFFDF8"},
                               {"ic_facture", "facture", "#FFFDF8"}, {"ic_camion", "camion", "#FFFDF8"}};
    QStringList liste;
    const QString dossier = dossierDocuments("icones");
    for (const I &i : icones) {
        const QString chemin = dossier + "/" + i.cid + ".png";
        if (!QFile::exists(chemin)) icone(i.nom, QColor(i.couleur), 48).save(chemin, "PNG");
        liste << QString("%1|%2").arg(i.cid, chemin);
    }
    return liste;
}

namespace {
QString img(const char *cid, int taille = 18)
{
    return QString("<img src=\"cid:%1\" width=\"%2\" height=\"%2\" alt=\"\" style=\"vertical-align:middle;border:0\">")
        .arg(cid).arg(taille);
}

QString bouton(const QString &lien, const QString &texte, const char *cid, bool plein, const QString &couleur)
{
    return QString("<a href=\"%1\" style=\"display:inline-block;text-decoration:none;padding:12px 22px;border-radius:10px;"
                   "font-weight:bold;font-size:15px;margin:4px;%2\">%3&nbsp;&nbsp;%4</a>")
        .arg(lien.toHtmlEscaped(),
             plein ? QString("background:%1;color:#FFFDF8;border:2px solid %1;").arg(couleur)
                   : QString("background:#FFFDF8;color:%1;border:2px solid #B4432F;").arg(couleur),
             img(cid), texte);
}

// cadre commun des e-mails : bandeau turquoise avec l'icône du document
QString gabarit(const char *cidIcone, const QString &titre, const QString &corps)
{
    return QString("<div style=\"font-family:'DS Manrope','Segoe UI',Roboto,Arial,sans-serif;color:#16363A;max-width:620px\">"
                   "<div style=\"background:#13878A;color:white;padding:16px 20px;border-radius:10px 10px 0 0;"
                   "border-bottom:4px solid #E2712B\"><table cellpadding=\"0\" cellspacing=\"0\"><tr>"
                   "<td style=\"padding-right:14px\">%1</td><td><b style=\"font-size:20px\">Dar el San3aa</b><br>%2</td>"
                   "</tr></table></div>"
                   "<div style=\"border:1px solid #EAE2D5;border-top:none;padding:18px 20px;border-radius:0 0 10px 10px\">"
                   "%3<p>Merci pour votre confiance !<br>L'équipe Dar el San3aa</p></div></div>")
        .arg(img(cidIcone, 34), titre.toHtmlEscaped(), corps);
}
} // namespace

#ifdef AVEC_COMMANDE   // calculs et e-mails des ventes
// Tableau « comment le total est calculé » : prix d'un paquet x paquets, total avant / après remise
QString tableCalculHtml(const QList<LigneDevis> &lignes, double brut, const QString &remise, double montantRemise,
                        double total)
{
    const QString td = "padding:7px 10px;border-bottom:1px solid #EAE2D5;";
    QString h = "<table style=\"border-collapse:collapse;width:100%\"><tr style=\"background:#F3EDE3;color:#13878A\">"
                "<th style=\"padding:7px 10px;text-align:left\">Article</th>"
                "<th style=\"padding:7px 10px;text-align:right\">Prix d'un paquet</th>"
                "<th style=\"padding:7px 10px\">Paquets</th>"
                "<th style=\"padding:7px 10px;text-align:right\">Montant</th></tr>";
    for (const LigneDevis &l : lignes)
        h += QString("<tr><td style=\"%1\"><b>%2</b><br><span style=\"color:#4B6461;font-size:12px\">"
                     "<span style=\"color:%3\">&#9679;</span> %4 · %5 pièces / paquet</span></td>"
                     "<td style=\"%1text-align:right\">%6 DT</td><td style=\"%1text-align:center\">× %7</td>"
                     "<td style=\"%1text-align:right\">%8 DT</td></tr>")
                 .arg(td, l.produit.toHtmlEscaped(), pastille(l.couleurCode), l.couleurNom.toHtmlEscaped())
                 .arg(l.piecesParPaquet()).arg(dt3(l.prixPaquet())).arg(l.paquets).arg(dt3(l.montant()));
    h += QString("<tr><td colspan=\"3\" style=\"padding:7px 10px;text-align:right\">Total avant remise</td>"
                 "<td style=\"padding:7px 10px;text-align:right\"><b>%1 DT</b></td></tr>").arg(dt3(brut));
    if (montantRemise > 0.0005)
        h += QString("<tr><td colspan=\"3\" style=\"padding:7px 10px;text-align:right;color:#13878A\">Remise%1</td>"
                     "<td style=\"padding:7px 10px;text-align:right;color:#13878A\"><b>&minus; %2 DT</b></td></tr>")
                 .arg(remise.isEmpty() ? QString() : " " + remise.toHtmlEscaped(), dt3(montantRemise));
    // prix HT : TVA + timbre fiscal, puis le net à payer TTC (même calcul que les documents)
    auto ligneHt = [&](const QString &cle, const QString &valeur) {
        h += QString("<tr><td colspan=\"3\" style=\"padding:5px 10px;text-align:right\">%1</td>"
                     "<td style=\"padding:5px 10px;text-align:right\">%2 DT</td></tr>").arg(cle, valeur);
    };
    ligneHt("<b>Total HT</b>", "<b>" + dt3(total) + "</b>");
    ligneHt(QString("TVA %1 %").arg(qRound(Produit::TAUX_TVA * 100)), dt3(total * Produit::TAUX_TVA));
    ligneHt("Timbre fiscal", dt3(total > 0 ? Produit::TIMBRE_FISCAL : 0.0));
    h += QString("<tr><td colspan=\"3\" style=\"padding:10px;text-align:right;font-size:17px;background:#0F6F74;color:#FFFDF8;"
                 "border-radius:8px 0 0 8px\"><b>Net à payer TTC</b></td><td style=\"padding:10px;text-align:right;"
                 "font-size:17px;background:#0F6F74;color:#FFFDF8;border-radius:0 8px 8px 0\"><b>%1 DT</b></td></tr></table>")
             .arg(dt3(ttcDepuisHt(total)));
    return h;
}

// Même calcul, en texte riche pour les fenêtres de l'application (aperçu d'impression, onglet Ventes)
QString calculTexteRiche(const QList<LigneDevis> &lignes, double brut, const QString &remise, double montantRemise,
                         double total)
{
    QString r = "<b style='color:#13878A;'>Détail du calcul</b><table width='100%' cellspacing='0' cellpadding='2'>";
    for (const LigneDevis &l : lignes)
        r += QString("<tr><td><span style='color:%1;'>●</span> %2 · %3<br><span style='color:#4B6461;'>%4 DT × %5</span></td>"
                     "<td align='right' valign='bottom'>%6 DT</td></tr>")
                 .arg(pastille(l.couleurCode), l.produit.toHtmlEscaped(), l.couleurNom.toHtmlEscaped(), dt3(l.prixPaquet()))
                 .arg(l.paquets).arg(dt3(l.montant()));
    r += QString("<tr><td style='border-top:1px solid #EAE2D5;'>Total avant remise</td>"
                 "<td align='right' style='border-top:1px solid #EAE2D5;'><b>%1 DT</b></td></tr>").arg(dt3(brut));
    if (montantRemise > 0.0005)
        r += QString("<tr><td style='color:#13878A;'>Remise %1</td><td align='right' style='color:#13878A;'><b>− %2 DT</b></td></tr>")
                 .arg(remise.toHtmlEscaped(), dt3(montantRemise));
    r += QString("<tr><td>Total HT</td><td align='right'><b>%1 DT</b></td></tr>"
                 "<tr><td>TVA %2 % + timbre fiscal</td><td align='right'>%3 DT</td></tr>"
                 "<tr><td style='font-size:14px;'><b>Net à payer TTC</b></td>"
                 "<td align='right' style='font-size:15px;color:#13878A;'><b>%4 DT</b></td></tr></table>")
             .arg(dt3(total)).arg(qRound(Produit::TAUX_TVA * 100))
             .arg(dt3(total > 0 ? total * Produit::TAUX_TVA + Produit::TIMBRE_FISCAL : 0.0), dt3(ttcDepuisHt(total)));
    return r;
}

CalculVente calculCommande(const QString &idCommande)
{
    CalculVente cv;
    Commande c;
    if (!c.chercher(idCommande)) return cv;
    cv.remisePct = c.getRemise();
    cv.devis = Devis::devisDeCommande(idCommande);
    bool depuisDevis = false;
    if (!cv.devis.isEmpty()) {
        Devis d;
        if (d.charger(cv.devis)) {
            QMap<int, int> parDevis, parCommande;
            for (const LigneDevis &l : d.lignes) parDevis[l.idProduit] += l.paquets;
            for (const LigneCommande &l : c.getLignes()) parCommande[l.idProduit] += l.quantite;
            if (parDevis == parCommande) {              // les lignes du devis (une par couleur) sont encore justes
                cv.lignes = d.lignes;
                depuisDevis = true;
            }
        }
    }
    if (!depuisDevis)
        for (const LigneCommande &lc : c.getLignes()) {
            Produit p;
            p.charger(lc.idProduit);
            LigneDevis l;
            l.idProduit = lc.idProduit;
            l.produit = lc.nom;
            l.couleurNom = p.couleur();
            l.couleurCode = p.codeAffiche();
            l.paquets = lc.quantite;
            l.composition = lc.composition;
            l.prixPiece = lc.pieces() > 0 ? lc.prix / lc.pieces() : 0;
            l.categorie = p.categorie();
            l.matiere = p.matiere();
            cv.lignes << l;
        }
    for (const LigneDevis &l : cv.lignes) cv.brut += l.montant();
    cv.brut = qRound64(cv.brut * 1000.0) / 1000.0;
    cv.total = qRound64(cv.brut * (100.0 - cv.remisePct) * 10.0) / 1000.0;
    cv.montantRemise = cv.brut - cv.total;
    if (cv.remisePct > 0)
        cv.remise = QLocale(QLocale::French).toString(cv.remisePct, 'f', cv.remisePct == std::floor(cv.remisePct) ? 0 : 2) + " %";
    return cv;
}

QString sujetMailDevis(const Devis &d)
{
    return QString("Dar el San3aa : votre devis %1 (%2 DT)").arg(d.numero, dt3(d.total()));
}

QString corpsMailDevis(const Devis &d, const QString &lien)
{
    QString boutons;
    if (!lien.isEmpty())
        boutons = QString("<div style=\"text-align:center;margin:20px 0 8px\">%1 %2</div>"
                          "<p style=\"text-align:center;color:#4B6461;font-size:13px;margin:0\">Le bouton ouvre la page de "
                          "votre devis : un seul clic pour confirmer ou refuser.</p>")
                      .arg(bouton(lien, "Confirmer la commande", "ic_ok", true, "#13878A"),
                           bouton(lien, "Refuser", "ic_non", false, "#B4432F"));
    const QString corps =
        QString("<p>Bonjour <b>%1</b>,</p><p>Merci pour votre demande. Voici votre devis <b>%2</b> du %3 "
                "(le PDF est joint à cet e-mail) :</p>%4"
                "<p>Ce devis est valable jusqu'au <b>%5</b>%6.</p>%7"
                "<p>Vous pouvez aussi répondre à cet e-mail ou nous appeler pour confirmer.</p>")
            .arg(d.client.toHtmlEscaped(), d.numero, d.date.toString("dd/MM/yyyy à HH:mm"),
                 tableCalculHtml(d.lignes, d.sousTotal(), remiseTexte(d).mid(7), d.montantRemise(), d.total()),
                 d.validite.toString("dd/MM/yyyy"),
                 d.dateLivraison.isValid() ? QString(" · livraison souhaitée le %1").arg(d.dateLivraison.toString("dd/MM/yyyy"))
                                           : QString(),
                 boutons);
    return gabarit("ic_doc", "Votre devis " + d.numero, corps);
}

QString numeroFacture(const QString &idCommande)
{
    // numéro légal : chronologique, sans trou ni doublon (FA-2026-0001...), attribué une seule fois
    // quand la commande est livrée (commande.cpp : ::numeroFacture)
    QString numero = ::numeroFacture(idCommande, false);
    if (numero.isEmpty()) {
        Commande c;
        if (c.chercher(idCommande) && c.getStatut() == "Livrée") numero = ::numeroFacture(idCommande, true);
    }
    return numero.isEmpty() ? QString("(à la livraison)") : numero;
}

QString corpsMailFacture(const Commande &c, const QString &numero, const QString &animation)
{
    const CalculVente cv = calculCommande(c.getId());
    const QString corps =
        QString("<p>Bonjour <b>%1</b>,</p><p>Vous avez bien reçu votre commande <b>%2</b> : merci ! Votre <b>facture %3</b> "
                "est jointe à cet e-mail (PDF), avec votre signature de réception.</p>%4"
                "<p>Paiement : <b>%5</b></p>")
            .arg(c.getClient().toHtmlEscaped(), c.getId(), numero,
                 tableCalculHtml(cv.lignes, cv.brut, cv.remise, cv.montantRemise, cv.total), c.getPaiement().toHtmlEscaped());
    return gabarit("ic_facture", "Votre facture " + numero, animation + corps);
}

// Bon de commande (« bc ») ou bon de livraison (« bl ») : PDF joint, calcul, lien de suivi
QString corpsMailDocument(const QString &type, const Commande &c)
{
    const CalculVente cv = calculCommande(c.getId());
    const QString lien = ServeurSuivi::instance().lien(c.getId());
    const bool bl = type == "bl";
    QString suivi;
    if (!lien.isEmpty())
        suivi = QString("<div style=\"text-align:center;margin:18px 0 6px\">%1</div>"
                        "<p style=\"text-align:center;color:#4B6461;font-size:13px;margin:0\">%2</p>")
                    .arg(bouton(lien, "Suivre ma commande", "ic_lien", true, "#13878A"),
                         bl ? QString("À la livraison, le livreur vous fait signer sur son téléphone.")
                            : QString("Suivez chaque étape de votre commande en direct."));
    const QString corps =
        QString("<p>Bonjour <b>%1</b>,</p><p>Voici votre <b>%2</b> (PDF joint à cet e-mail).%3</p>%4%5")
            .arg(c.getClient().toHtmlEscaped(),
                 bl ? QString("bon de livraison %1").arg(c.getNumLivraison()) : QString("bon de commande %1").arg(c.getId()),
                 bl ? QString(" Livraison prévue le <b>%1</b> à %2%3.")
                          .arg(c.getDateLivraison().toString("dd/MM/yyyy"), c.getAdresse().toHtmlEscaped(),
                               c.getLivreur().isEmpty() ? QString() : " par " + c.getLivreur().toHtmlEscaped())
                    : QString(),
                 tableCalculHtml(cv.lignes, cv.brut, cv.remise, cv.montantRemise, cv.total), suivi);
    return gabarit(bl ? "ic_camion" : "ic_doc",
                   bl ? "Bon de livraison " + c.getNumLivraison() : "Bon de commande " + c.getId(), corps);
}

#endif // AVEC_COMMANDE
} // namespace DevisUi

#ifdef AVEC_COMMANDE   // devis, facture, ventes, bons, avoirs : avec le module Commande
//  DEVIS A4
//    page 1 : bandeau, émetteur / client, 2 rangées de 3 cartes
//    pages suivantes : 3 rangées ; la dernière page garde la place des totaux (2 rangées au plus)
DevisImprimable::DevisImprimable(const Devis &d, const QString &lien)
    : m_d(d), m_lien(lien)
{
    for (const LigneDevis &l : m_d.lignes) m_photos << DevisUi::photoCouleur(l.idProduit, l.couleurCode);
    const int n = int(m_d.lignes.size());
    // bloc du bas : détail du calcul (une ligne par article), cachet, QR code ; jamais plus haut qu'une page
    const qreal limite = HAUTEUR - 96, hautPage = 256, hautPage1 = 256 + 130 + 24;
    const qreal fixe = 34 + 30 + 10 + 36 + (m_d.montantRemise() > 0 ? 36 : 0) + 84 + 30;
    m_hLigneCalcul = qBound<qreal>(18, (limite - hautPage - 40 - fixe) / qMax(1, n), 32);
    m_hBloc = qMax<qreal>(300, fixe + n * m_hLigneCalcul) + (m_d.note.trimmed().isEmpty() ? 0 : 46);
    const qreal hRangee = H_CARTE + 24;
    auto rangees = [&](qreal place) { return place < H_CARTE ? 0 : int((place + 24) / hRangee); };
    int debut = 0;
    bool premiere = true;
    while (true) {
        const qreal y0 = premiere ? hautPage1 : hautPage;
        const int reste = n - debut;
        Page pg;
        pg.debut = debut;
        pg.coordonnees = premiere;
        const int avecTotaux = rangees(limite - y0 - 24 - m_hBloc) * 3;
        if (reste <= avecTotaux) {                         // tout le reste + le bloc du calcul
            pg.nombre = reste;
            pg.totaux = true;
            m_pages << pg;
            break;
        }
        pg.nombre = qMin(reste, rangees(limite - y0) * 3);   // cette page : des cartes seulement
        m_pages << pg;
        debut += pg.nombre;
        premiere = false;
    }
}

void DevisImprimable::dessinerPage(QPainter &p, int page) const
{
    using namespace dessin;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.fillRect(QRect(0, 0, LARGEUR, HAUTEUR), Qt::white);   // PDF : toujours sur fond blanc
    const Page pg = m_pages.value(page);

    enTete(p, "Devis", "Dar el san3aa  ·  Atelier de confection — vente en paquets XS → XXL",
           QString("N° %1   ·   édité le %2 à %3   ·   valable jusqu'au %4")
               .arg(m_d.numero, m_d.date.toString("dd/MM/yyyy"), m_d.date.toString("HH:mm"),
                    m_d.validite.toString("dd/MM/yyyy")));

    const qreal marge = 60, ecart = 26;
    qreal y = 256;
    if (pg.coordonnees) {
        const qreal l = (LARGEUR - 2 * marge - 30) / 2;
        cadreTexte(p, QRectF(marge, y, l, 130), "Émetteur",
                   {"Dar el san3aa", "Atelier de confection — vente en gros", "Tunis, Tunisie"}, true);
        QStringList client = {m_d.client};
        client << (m_d.email.isEmpty() ? QString("E-mail : —") : m_d.email);
        QStringList ligne3;
        if (!m_d.tel.isEmpty()) ligne3 << "Tél. " + m_d.tel;
        if (!m_d.adresse.isEmpty()) ligne3 << m_d.adresse;
        client << (ligne3.isEmpty() ? QString("—") : ligne3.join("  ·  "));
        cadreTexte(p, QRectF(marge + l + 30, y, l, 130), "Client", client, true);
        y += 130 + 24;
    }

    // cartes
    const qreal lCarte = (LARGEUR - 2 * marge - 2 * ecart) / 3.0;
    const qreal hCarte = H_CARTE;
    for (int i = 0; i < pg.nombre; ++i)
        dessinerCarte(p, QRectF(marge + (i % 3) * (lCarte + ecart), y + (i / 3) * (hCarte + 24), lCarte, hCarte),
                      pg.debut + i);
    const int rangees = (pg.nombre + 2) / 3;
    y += rangees * hCarte + qMax(0, rangees - 1) * 24 + 24;
    if (m_d.lignes.isEmpty()) {
        p.setPen(GRIS);
        p.setFont(police(24));
        Langue::drawText(p, QRectF(0, y, LARGEUR, 80), Qt::AlignCenter, "Aucun article dans ce devis.");
        y += 100;
    }
    if (pg.totaux) dessinerTotaux(p, y);

    piedDePage(p, QString("Devis valable jusqu'au %1 · il devient une commande dès votre confirmation (lien, e-mail ou téléphone).")
                      .arg(m_d.validite.toString("dd/MM/yyyy")),
               page, nombrePages());
    p.restore();
}

void DevisImprimable::dessinerCarte(QPainter &p, const QRectF &r, int index) const
{
    using namespace dessin;
    const LigneDevis &l = m_d.lignes[index];
    p.save();
    QPainterPath forme;
    forme.addRoundedRect(r, 18, 18);
    p.fillPath(forme, Qt::white);
    p.setPen(QPen(BORD, 2));
    p.drawPath(forme);

    // photo (dans la couleur demandée)
    const QRectF zonePhoto(r.left(), r.top(), r.width(), 152);
    p.save();
    QPainterPath clip;
    clip.addRoundedRect(QRectF(zonePhoto.left(), zonePhoto.top(), zonePhoto.width(), zonePhoto.height() + 20), 18, 18);
    QPainterPath rect;
    rect.addRect(zonePhoto);
    p.setClipPath(clip.intersected(rect));
    p.fillRect(zonePhoto, fondSaison(l.saison));
    const QImage photo = m_photos.value(index);
    if (!photo.isNull()) {   // l'article entier (pas recadré), comme sur la photo du catalogue
        const QSizeF t = QSizeF(photo.size()).scaled(zonePhoto.size() * 0.92, Qt::KeepAspectRatio);
        p.drawImage(QRectF(zonePhoto.center().x() - t.width() / 2, zonePhoto.center().y() - t.height() / 2, t.width(), t.height()),
                    photo, QRectF(photo.rect()));
    } else {
        dessinerPhoto(p, zonePhoto, QString());
    }
    p.restore();

    // badges : saison à gauche, paquets demandés à droite
    if (!l.saison.isEmpty()) {
        p.setFont(police(17, true));
        const QString nomS = Produit::nomSaison(l.saison);
        const QRectF badge(r.left() + 14, r.top() + 14, p.fontMetrics().horizontalAdvance(nomS) + 34, 32);
        QPainterPath pb;
        pb.addRoundedRect(badge, 16, 16);
        p.fillPath(pb, QColor(255, 255, 255, 230));
        p.setPen(couleurSaison(l.saison));
        Langue::drawText(p, badge, Qt::AlignCenter, nomS);
    }
    {
        p.setFont(police(15, true));
        const QString t = QString("× %1 paquet%2").arg(l.paquets).arg(l.paquets > 1 ? "s" : "");
        const qreal lb = p.fontMetrics().horizontalAdvance(t) + 26;
        const QRectF badge(r.right() - 14 - lb, r.top() + 14, lb, 30);
        QPainterPath pb;
        pb.addRoundedRect(badge, 15, 15);
        p.fillPath(pb, TEAL);
        p.setPen(Qt::white);
        Langue::drawText(p, badge, Qt::AlignCenter, t);
    }

    const qreal x = r.left() + 20, largeur = r.width() - 40;
    qreal y = zonePhoto.bottom() + 10;
    p.setPen(QColor("#0F6F74"));
    p.setFont(police(26, true));
    Langue::drawText(p, QRectF(x, y, largeur, 34), Qt::AlignLeft | Qt::AlignVCenter, couper(p, l.produit, largeur));
    y += 36;

    p.setPen(QPen(QColor("#C4ECE2"), 1.5));
    p.setBrush(QColor(l.couleurCode));
    p.drawEllipse(QRectF(x, y + 5, 18, 18));
    p.setBrush(Qt::NoBrush);
    QStringList details = {l.couleurNom};
    if (!l.categorie.isEmpty()) details << l.categorie;
    if (!l.matiere.isEmpty()) details << l.matiere;
    p.setPen(QColor("#13878A"));
    p.setFont(police(19));
    Langue::drawText(p, QRectF(x + 28, y, largeur - 28, 28), Qt::AlignLeft | Qt::AlignVCenter, couper(p, details.join(" · "), largeur - 28));
    y += 30;

    p.setPen(GRIS);
    p.setFont(police(15));
    Langue::drawText(p, QRectF(x, y, largeur, 24), Qt::AlignLeft | Qt::AlignVCenter,
               couper(p, QString("%1 pièces : %2").arg(l.piecesParPaquet()).arg(compoLisible(l.composition)), largeur));
    y += 30;
    p.setPen(QPen(BORD, 1.5));
    p.drawLine(QPointF(x, y), QPointF(x + largeur, y));
    y += 6;

    p.setPen(GRIS);
    p.setFont(police(16));
    Langue::drawText(p, QRectF(x, y, largeur, 22), Qt::AlignLeft | Qt::AlignVCenter, "Prix d'une pièce : " + dt(l.prixPiece));
    y += 22;
    p.setPen(TEAL);
    p.setFont(police(26, true));
    const QString prix = dt(l.prixPaquet());
    Langue::drawText(p, QRectF(x, y, largeur, 36), Qt::AlignLeft | Qt::AlignVCenter, prix);
    const qreal lp = p.fontMetrics().horizontalAdvance(prix);
    p.setPen(GRIS);
    p.setFont(police(17));
    Langue::drawText(p, QRectF(x + lp + 6, y + 3, largeur - lp - 6, 34), Qt::AlignLeft | Qt::AlignVCenter, "/ paquet");

    // bande du bas : montant de la ligne
    const QRectF bande(r.left() + 12, r.bottom() - 52, r.width() - 24, 40);
    QPainterPath pbande;
    pbande.addRoundedRect(bande, 12, 12);
    p.fillPath(pbande, QColor("#E4EFEA"));
    p.setPen(TEXTE);
    p.setFont(police(17));
    Langue::drawText(p, bande.adjusted(14, 0, -14, 0), Qt::AlignLeft | Qt::AlignVCenter,
               QString("%1 pièces").arg(l.paquets * l.piecesParPaquet()));
    p.setPen(QColor("#0F6F74"));
    p.setFont(police(19, true));
    Langue::drawText(p, bande.adjusted(14, 0, -14, 0), Qt::AlignRight | Qt::AlignVCenter, dt(l.montant()));
    p.restore();
}

qreal DevisImprimable::dessinerTotaux(QPainter &p, qreal y) const
{
    using namespace dessin;
    const qreal marge = 60;

    // ---- à droite : détail du calcul (prix d'un paquet x paquets = montant), avant / après remise ----
    const qreal lr = 590, xr = LARGEUR - marge - lr;
    qreal yr = y;
    p.setPen(TEAL);
    p.setFont(police(19, true));
    Langue::drawText(p, QRectF(xr, yr, lr, 30), Qt::AlignLeft | Qt::AlignVCenter, "Détail du calcul");
    yr += 34;
    const qreal cArticle = 235, cPrix = 145, cPaquets = 74, cMontant = lr - cArticle - cPrix - cPaquets;
    QPainterPath fondEntete;
    fondEntete.addRoundedRect(QRectF(xr, yr, lr, 28), 8, 8);
    p.fillPath(fondEntete, QColor("#E4EFEA"));
    p.setPen(QColor("#13878A"));
    p.setFont(police(14, true));
    Langue::drawText(p, QRectF(xr + 10, yr, cArticle - 10, 28), Qt::AlignLeft | Qt::AlignVCenter, "Article");
    Langue::drawText(p, QRectF(xr + cArticle, yr, cPrix - 6, 28), Qt::AlignRight | Qt::AlignVCenter, "Prix d'un paquet");
    Langue::drawText(p, QRectF(xr + cArticle + cPrix, yr, cPaquets, 28), Qt::AlignCenter, "Paquets");
    Langue::drawText(p, QRectF(xr + lr - cMontant, yr, cMontant - 10, 28), Qt::AlignRight | Qt::AlignVCenter, "Montant");
    yr += 30;
    const qreal h = m_hLigneCalcul;
    const int taille = h >= 28 ? 16 : h >= 22 ? 14 : 12;
    for (const LigneDevis &l : m_d.lignes) {
        p.setPen(QPen(QColor("#C4ECE2"), 1));
        p.setBrush(QColor(l.couleurCode));
        p.drawEllipse(QRectF(xr + 10, yr + h / 2 - 6, 12, 12));
        p.setBrush(Qt::NoBrush);
        p.setPen(TEXTE);
        p.setFont(police(taille));
        Langue::drawText(p, QRectF(xr + 28, yr, cArticle - 32, h), Qt::AlignLeft | Qt::AlignVCenter,
                   couper(p, QString("%1 · %2").arg(l.produit, l.couleurNom), cArticle - 32));
        Langue::drawText(p, QRectF(xr + cArticle, yr, cPrix - 6, h), Qt::AlignRight | Qt::AlignVCenter, dt(l.prixPaquet()));
        p.setPen(TEAL);
        p.setFont(police(taille, true));
        Langue::drawText(p, QRectF(xr + cArticle + cPrix, yr, cPaquets, h), Qt::AlignCenter, QString("× %1").arg(l.paquets));
        p.setPen(TEXTE);
        Langue::drawText(p, QRectF(xr + lr - cMontant, yr, cMontant - 10, h), Qt::AlignRight | Qt::AlignVCenter, dt(l.montant()));
        yr += h;
        p.setPen(QPen(QColor("#E4EFEA"), 1));
        p.drawLine(QPointF(xr, yr), QPointF(xr + lr, yr));
    }
    yr += 10;
    auto ligne = [&](const QString &etiquette, const QString &valeur, const QColor &couleur) {
        p.setPen(GRIS);
        p.setFont(police(18));
        Langue::drawText(p, QRectF(xr + 10, yr, 360, 34), Qt::AlignLeft | Qt::AlignVCenter, etiquette);
        p.setPen(couleur);
        p.setFont(police(19, true));
        Langue::drawText(p, QRectF(xr + 370, yr, lr - 380, 34), Qt::AlignRight | Qt::AlignVCenter, valeur);
        yr += 36;
    };
    ligne(QString("Total avant remise · %1 paquet(s)").arg(m_d.totalPaquets()), dt(m_d.sousTotal()), TEXTE);
    if (m_d.montantRemise() > 0) ligne(remiseTexte(m_d), "− " + dt(m_d.montantRemise()), QColor("#13878A"));
    QPainterPath total;
    total.addRoundedRect(QRectF(xr, yr, lr, 74), 14, 14);
    p.fillPath(total, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(21, true));
    Langue::drawText(p, QRectF(xr + 22, yr, 260, 74), Qt::AlignLeft | Qt::AlignVCenter, "Total après remise");
    p.setFont(police(32, true));
    Langue::drawText(p, QRectF(xr + 240, yr, lr - 262, 74), Qt::AlignRight | Qt::AlignVCenter, dt(m_d.total()));
    yr += 84;
    p.setPen(GRIS);
    p.setFont(police(16));
    if (m_d.dateLivraison.isValid())
        Langue::drawText(p, QRectF(xr, yr, lr, 26), Qt::AlignRight | Qt::AlignVCenter,
                   "Livraison souhaitée : " + m_d.dateLivraison.toString("dd/MM/yyyy"));

    // ---- à gauche : cachet (date et heure du devis) ; dessous : QR code pour répondre ----
    const qreal lg = xr - 30 - marge;                  // ~470
    DevisUi::dessinerCachet(p, QPointF(marge + 125, y + 125), 115, "DEVIS", m_d.date);
    p.setPen(GRIS);
    p.setFont(police(14));
    Langue::drawText(p, QRectF(marge, y + 246, 250, 22), Qt::AlignCenter, "Cachet de Dar el san3aa");
    const qreal xq = marge + 262, lq = lg - 262;
    if (!m_lien.isEmpty()) {
        const qreal cote = qMin<qreal>(196, lq);
        QrCode::dessiner(p, QRectF(xq + (lq - cote) / 2, y + 8, cote, cote), m_lien.toUtf8());
        p.setPen(TEXTE);
        p.setFont(police(15, true));
        Langue::drawText(p, QRectF(xq, y + cote + 12, lq, 24), Qt::AlignCenter, "Scannez pour confirmer");
        p.setPen(GRIS);
        p.setFont(police(13));
        Langue::drawText(p, QRectF(xq, y + cote + 36, lq, 40), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
                   "ou répondez à l'e-mail / appelez-nous");
    } else {
        const QRectF cadre(xq, y + 10, lq, 230);
        p.setPen(QPen(BORD, 2, Qt::DashLine));
        p.drawRoundedRect(cadre, 14, 14);
        p.setPen(TEXTE);
        p.setFont(police(16, true));
        Langue::drawText(p, cadre.adjusted(14, 18, -14, -14), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
                   "Pour confirmer ce devis :");
        p.setPen(GRIS);
        p.setFont(police(15));
        Langue::drawText(p, cadre.adjusted(14, 56, -14, -14), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
                   "répondez à l'e-mail du devis ou appelez-nous : la commande est lancée dès votre accord.");
    }
    if (!m_d.note.trimmed().isEmpty()) {
        p.setPen(TEXTE);
        p.setFont(police(15));
        Langue::drawText(p, QRectF(marge, y + m_hBloc - 40, LARGEUR - 2 * marge, 40), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                   couper(p, "Note : " + m_d.note.simplified(), (LARGEUR - 2 * marge) * 1.9));
    }
    return y + m_hBloc;
}

//  FACTURE A4 : commande livrée, lignes du devis (couleurs) si la commande vient d'un devis,
//  signature du client (lien de suivi ou tablette) et cachet
FactureImprimable::FactureImprimable(const QString &idCommande)
{
    Commande c;
    if (!c.chercher(idCommande)) return;
    m_valide = true;
    m_idCommande = idCommande;
    m_numero = DevisUi::numeroFacture(idCommande);
    m_numLivraison = c.getNumLivraison();
    m_client = c.getClient();
    m_adresse = c.getAdresse();
    m_paiement = c.getPaiement();
    m_livreur = c.getLivreur();
    m_statut = c.getStatut();
    m_dateCommande = c.getDate();
    m_date = c.getStatut() == "Livrée" && c.getDateLivraison().isValid() ? c.getDateLivraison() : QDate::currentDate();
    const ClientDevis cl = Devis::infosClient(c.getIdClient());
    m_email = cl.email;
    m_tel = cl.tel;
    m_remisePct = c.getRemise();
    m_mfClient = matriculeFiscalClient(c.getIdClient());
    m_mode = modePaiementCommande(idCommande);
    m_signature = QImage(Commande::cheminSignature(idCommande));
    // heure du cachet : celle de la signature de réception (sinon maintenant)
    const QFileInfo infoSignature(Commande::cheminSignature(idCommande));
    m_quand = infoSignature.exists() ? infoSignature.lastModified() : QDateTime(m_date, QTime::currentTime());

    // lignes du devis (une par couleur) si elles correspondent encore à la commande
    m_devis = Devis::devisDeCommande(idCommande);
    bool depuisDevis = false;
    if (!m_devis.isEmpty()) {
        Devis d;
        if (d.charger(m_devis)) {
            QMap<int, int> parDevis, parCommande;
            for (const LigneDevis &l : d.lignes) parDevis[l.idProduit] += l.paquets;
            for (const LigneCommande &l : c.getLignes()) parCommande[l.idProduit] += l.quantite;
            if (parDevis == parCommande) {
                m_lignes = d.lignes;
                depuisDevis = true;
            }
        }
    }
    if (!depuisDevis) {
        for (const LigneCommande &lc : c.getLignes()) {
            Produit p;
            p.charger(lc.idProduit);
            LigneDevis l;
            l.idProduit = lc.idProduit;
            l.produit = lc.nom;
            l.couleurNom = p.couleur();
            l.couleurCode = p.codeAffiche();
            l.paquets = lc.quantite;
            l.composition = lc.composition;
            l.prixPiece = lc.pieces() > 0 ? lc.prix / lc.pieces() : 0;
            l.categorie = p.categorie();
            l.matiere = p.matiere();
            m_lignes << l;
        }
    }
    for (const LigneDevis &l : m_lignes) m_brut += l.montant();
    m_brut = qRound64(m_brut * 1000.0) / 1000.0;
    m_total = qRound64(m_brut * (100.0 - m_remisePct) * 10.0) / 1000.0;
}

void FactureImprimable::dessinerPage(QPainter &p, int) const
{
    using namespace dessin;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.fillRect(QRect(0, 0, LARGEUR, HAUTEUR), Qt::white);
    const qreal marge = 60, largeur = LARGEUR - 2 * marge;

    QStringList refs = {"Commande " + m_idCommande};
    if (!m_devis.isEmpty()) refs << "Devis " + m_devis;
    refs << "Livraison " + m_numLivraison;
    enTete(p, "Facture", "Dar el san3aa  ·  Atelier de confection — vente en paquets XS → XXL",
           QString("N° %1   ·   le %2   ·   %3").arg(m_numero, m_date.toString("dd/MM/yyyy"), refs.join("  ·  ")));

    qreal y = 256;
    const qreal lc = (largeur - 30) / 2;
    cadreTexte(p, QRectF(marge, y, lc, 176), "Émetteur",
               {Entreprise::RAISON_SOCIALE, Entreprise::ADRESSE,
                "MF : " + Entreprise::MATRICULE + "  ·  RNE : " + Entreprise::RNE}, true);
    QStringList ligne3;
    if (!m_tel.isEmpty()) ligne3 << "Tél. " + m_tel;
    if (!m_adresse.isEmpty()) ligne3 << m_adresse;
    cadreTexte(p, QRectF(marge + lc + 30, y, lc, 176), "Client",
               {m_client, ligne3.isEmpty() ? QString("—") : ligne3.join("  ·  "),
                m_mfClient.isEmpty() ? QString("MF : — (client particulier)") : "MF : " + m_mfClient},
               true);
    y += 176 + 26;

    p.setPen(GRIS);
    p.setFont(police(17));
    Langue::drawText(p, QRectF(marge, y, largeur, 28), Qt::AlignLeft | Qt::AlignVCenter,
               QString("Commande du %1  ·  livrée le %2%3")
                   .arg(m_dateCommande.toString("dd/MM/yyyy"), m_date.toString("dd/MM/yyyy"),
                        m_livreur.isEmpty() ? QString() : "  ·  livreur : " + m_livreur));
    y += 42;

    // tableau
    const qreal lArticle = 350, lCompo = 230, lPrix = 125, lPaquet = 140, lPaquets = 90;   // montant : le reste (~185)
    const qreal xCompo = marge + lArticle, xPrix = xCompo + lCompo, xPaquet = xPrix + lPrix, xPaquets = xPaquet + lPaquet,
                xMontant = xPaquets + lPaquets, lMontant = marge + largeur - xMontant;
    const qreal hl = 44;
    QPainterPath entete;
    entete.addRoundedRect(QRectF(marge, y, largeur, hl), 10, 10);
    p.fillPath(entete, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(16, true));
    Langue::drawText(p, QRectF(marge + 18, y, lArticle - 18, hl), Qt::AlignLeft | Qt::AlignVCenter, "Article");
    Langue::drawText(p, QRectF(xCompo, y, lCompo, hl), Qt::AlignLeft | Qt::AlignVCenter, "Pièces par paquet");
    Langue::drawText(p, QRectF(xPrix, y, lPrix - 10, hl), Qt::AlignRight | Qt::AlignVCenter, "Prix pièce");
    Langue::drawText(p, QRectF(xPaquet, y, lPaquet - 10, hl), Qt::AlignRight | Qt::AlignVCenter, "Prix paquet");
    Langue::drawText(p, QRectF(xPaquets, y, lPaquets, hl), Qt::AlignCenter, "Paquets");
    Langue::drawText(p, QRectF(xMontant, y, lMontant - 16, hl), Qt::AlignRight | Qt::AlignVCenter, "Montant");
    y += hl;
    const qreal disponible = 1754 - 92 - 420 - y;     // place pour les lignes (bas : totaux, signature)
    const qreal hr = m_lignes.isEmpty() ? 74 : qBound<qreal>(40, disponible / m_lignes.size(), 74);
    for (int i = 0; i < m_lignes.size(); ++i) {
        const LigneDevis &l = m_lignes[i];
        if (y + hr > 1754 - 92 - 420) break;          // (très longue commande : le reste ne tient pas)
        if (i % 2) p.fillRect(QRectF(marge, y, largeur, hr), FOND);
        // vignette
        const QImage photo = DevisUi::photoCouleur(l.idProduit, l.couleurCode);
        const QRectF vig(marge + 12, y + 6, (hr - 12) * 0.85, hr - 12);
        if (!photo.isNull()) {
            p.save();
            QPainterPath f;
            f.addRoundedRect(vig, 8, 8);
            p.setClipPath(f);
            p.fillRect(vig, QColor("#E4EFEA"));
            const QSizeF t = QSizeF(photo.size()).scaled(vig.size(), Qt::KeepAspectRatio);
            p.drawImage(QRectF(vig.center().x() - t.width() / 2, vig.center().y() - t.height() / 2, t.width(), t.height()),
                        photo, QRectF(photo.rect()));
            p.restore();
        }
        const qreal xt = vig.right() + 14, lt = lArticle - (xt - marge) - 8;
        p.setPen(TEXTE);
        p.setFont(police(18, true));
        Langue::drawText(p, QRectF(xt, y + 4, lt, hr / 2), Qt::AlignLeft | Qt::AlignBottom, couper(p, l.produit, lt));
        p.setPen(QPen(QColor("#C4ECE2"), 1));
        p.setBrush(QColor(l.couleurCode));
        p.drawEllipse(QRectF(xt, y + hr / 2 + 6, 14, 14));
        p.setBrush(Qt::NoBrush);
        p.setPen(GRIS);
        p.setFont(police(15));
        Langue::drawText(p, QRectF(xt + 20, y + hr / 2 + 2, lt - 20, 22), Qt::AlignLeft | Qt::AlignVCenter, couper(p, l.couleurNom, lt - 20));
        p.setPen(TEXTE);
        p.setFont(police(15));
        Langue::drawText(p, QRectF(xCompo, y, lCompo - 8, hr), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                   QString("%1 : %2").arg(l.piecesParPaquet()).arg(compoLisible(l.composition, " · ")));
        p.setFont(police(17));
        Langue::drawText(p, QRectF(xPrix, y, lPrix - 10, hr), Qt::AlignRight | Qt::AlignVCenter, dt(l.prixPiece));
        Langue::drawText(p, QRectF(xPaquet, y, lPaquet - 10, hr), Qt::AlignRight | Qt::AlignVCenter, dt(l.prixPaquet()));
        p.setPen(TEAL);
        p.setFont(police(19, true));
        Langue::drawText(p, QRectF(xPaquets, y, lPaquets, hr), Qt::AlignCenter, QString::number(l.paquets));
        p.setPen(TEXTE);
        p.setFont(police(17, true));
        Langue::drawText(p, QRectF(xMontant, y, lMontant - 16, hr), Qt::AlignRight | Qt::AlignVCenter, dt(l.montant()));
        y += hr;
    }
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(marge, y), QPointF(marge + largeur, y));
    y += 30;

    // bas de page : cachet, signature du client, totaux
    const qreal lr = 450, xr = LARGEUR - marge - lr;
    qreal yr = y;
    auto ligne = [&](const QString &etiquette, const QString &valeur, const QColor &couleur) {
        p.setPen(GRIS);
        p.setFont(police(19));
        Langue::drawText(p, QRectF(xr, yr, 250, 34), Qt::AlignLeft | Qt::AlignVCenter, etiquette);
        p.setPen(couleur);
        p.setFont(police(20, true));
        Langue::drawText(p, QRectF(xr + 200, yr, lr - 200, 34), Qt::AlignRight | Qt::AlignVCenter, valeur);
        yr += 38;
    };
    ligne("Total avant remise", dt(m_brut), TEXTE);
    if (m_remisePct > 0)
        ligne(QString("Remise %1 %").arg(QLocale(QLocale::French).toString(m_remisePct, 'f', m_remisePct == std::floor(m_remisePct) ? 0 : 2)),
              "− " + dt(m_brut - m_total), QColor("#13878A"));
    const double ttc = ttcDepuisHt(m_total);
    ligne("Total HT", dt(m_total), TEXTE);
    ligne(QString("TVA %1 %").arg(qRound(Produit::TAUX_TVA * 100)), dt(m_total * Produit::TAUX_TVA), TEXTE);
    ligne("Timbre fiscal", dt(m_total > 0 ? Produit::TIMBRE_FISCAL : 0.0), TEXTE);
    yr += 6;
    QPainterPath total;
    total.addRoundedRect(QRectF(xr, yr, lr, 74), 14, 14);
    p.fillPath(total, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(19, true));
    Langue::drawText(p, QRectF(xr + 20, yr, 200, 74), Qt::AlignLeft | Qt::AlignVCenter, "Net à payer TTC");
    p.setFont(police(30, true));
    Langue::drawText(p, QRectF(xr + 190, yr, lr - 210, 74), Qt::AlignRight | Qt::AlignVCenter, dt(ttc));
    yr += 86;
    {
        const bool paye = m_paiement == "Payé";
        p.setFont(police(17, true));
        const QString t = "Paiement : " + m_paiement + (m_mode.isEmpty() ? QString() : " · " + m_mode.section(" · ", 0, 0));
        const qreal lb = p.fontMetrics().horizontalAdvance(t) + 30;
        const QRectF badge(xr + lr - lb, yr, lb, 34);
        QPainterPath pb;
        pb.addRoundedRect(badge, 17, 17);
        p.fillPath(pb, paye ? QColor("#E2EEE4") : QColor("#F6EACB"));
        p.setPen(paye ? QColor("#13878A") : QColor("#C2861E"));
        Langue::drawText(p, badge, Qt::AlignCenter, t);
    }

    // cachet
    DevisUi::dessinerCachet(p, QPointF(marge + 130, y + 140), 118, "FACTURE", m_quand);
    // signature du client
    const QRectF cadreSig(marge + 290, y, xr - 30 - (marge + 290), 260);
    p.setPen(QPen(BORD, 2, Qt::DashLine));
    p.drawRoundedRect(cadreSig, 14, 14);
    p.setPen(GRIS);
    p.setFont(police(16, true));
    Langue::drawText(p, QRectF(cadreSig.left() + 16, cadreSig.top() + 10, cadreSig.width() - 32, 26), Qt::AlignLeft | Qt::AlignVCenter,
               "Reçu et signé par le client");
    if (!m_signature.isNull()) {
        const QRectF zone = cadreSig.adjusted(16, 42, -16, -44);
        const QSizeF t = QSizeF(m_signature.size()).scaled(zone.size(), Qt::KeepAspectRatio);
        p.drawImage(QRectF(zone.center().x() - t.width() / 2, zone.center().y() - t.height() / 2, t.width(), t.height()),
                    m_signature, QRectF(m_signature.rect()));
        p.setPen(GRIS);
        p.setFont(police(14));
        Langue::drawText(p, QRectF(cadreSig.left() + 16, cadreSig.bottom() - 36, cadreSig.width() - 32, 26), Qt::AlignLeft | Qt::AlignVCenter,
                   couper(p, m_client + " · " + m_date.toString("dd/MM/yyyy"), cadreSig.width() - 32));
    } else {
        p.setPen(QColor("#C4ECE2"));
        p.setFont(police(16));
        Langue::drawText(p, cadreSig.adjusted(16, 40, -16, -16), Qt::AlignCenter | Qt::TextWordWrap,
                   m_statut == "Livrée" ? QString("Livrée sans signature enregistrée") : QString("Signature à la réception"));
    }

    // somme en toutes lettres (factures tunisiennes) + règlement
    p.setPen(TEXTE);
    p.setFont(police(17, true));
    Langue::drawText(p, QRectF(marge, qMax(yr + 50, y + 280), largeur, 30), Qt::AlignLeft | Qt::AlignVCenter,
               couper(p, "Arrêtée la présente facture à la somme de : " + montantEnLettres(ttc) + " TTC.", largeur));
    p.setPen(GRIS);
    p.setFont(police(15));
    Langue::drawText(p, QRectF(marge, qMax(yr + 50, y + 280) + 32, largeur, 28), Qt::AlignLeft | Qt::AlignVCenter,
               couper(p, "Règlement : espèces, chèque, virement ou traite · montants en dinars tunisiens (DT) · " + Entreprise::RIB, largeur));
    piedDePage(p, couper(p, QString("Facture %1 · %2").arg(m_numero, Entreprise::mentionsLegales()), largeur - 200), 0, 1);
    p.restore();
}

#endif // AVEC_COMMANDE
//  2. FENÊTRES (méthodes de MainWindow)
namespace {

// Fenêtre au style des pages Produits (bandeau, cartes, barre du bas), palette claire
QFrame *preparerDialogue(QDialog &f, const QString &titre, int l, int h, QWidget *parent)
{
    f.setWindowTitle(titre);
    Q_UNUSED(parent);
    tailleFenetre(&f, l, h);                     // d'après l'écran, pas d'après la fenêtre parente
    Dialogue::paletteClaire(&f);
    auto *page = new QFrame;
    page->setObjectName("pageForm");
    page->setStyleSheet(STYLE_FORMULAIRE);
    auto *cadre = new QVBoxLayout(&f);
    cadre->setContentsMargins(0, 0, 0, 0);
    cadre->addWidget(page);
    return page;
}

QPixmap rond(const QString &code, int d = 14)
{
    const qreal r = qApp->devicePixelRatio();
    QPixmap pm(qRound(d * r), qRound(d * r));
    pm.setDevicePixelRatio(r);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#C4ECE2"), 1));
    p.setBrush(QColor(code));
    p.drawEllipse(QRectF(0.5, 0.5, d - 1, d - 1));
    return pm;
}

QPixmap vignetteArrondie(const QImage &img, int l, int h)
{
    const qreal r = qApp->devicePixelRatio();
    QPixmap pm(qRound(l * r), qRound(h * r));
    pm.setDevicePixelRatio(r);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath f;
    f.addRoundedRect(QRectF(0, 0, l, h), 10, 10);
    p.setClipPath(f);
    p.fillRect(QRectF(0, 0, l, h), ProduitInterface::FOND_PHOTO);
    if (!img.isNull()) {
        const QSizeF t = QSizeF(img.size()).scaled(QSizeF(l, h), Qt::KeepAspectRatio);
        p.drawImage(QRectF((l - t.width()) / 2, (h - t.height()) / 2, t.width(), t.height()), img, QRectF(img.rect()));
    }
    return pm;
}

QString styleBadge(const QString &statut)
{
    static const QHash<QString, QPair<QString, QString>> c = {
        {"Brouillon", {"#EEF3F3", "#50777B"}}, {"Envoyé", {"#E6F1FB", "#2B7FB0"}}, {"Expiré", {"#FFEBDD", "#D9640F"}},
        {"Confirmé", {"#E4F5EA", "#1E8E5A"}},  {"Refusé", {"#FDE8E6", "#C0392B"}}};
    const auto s = c.value(statut, {"#EEF3F3", "#50777B"});
    return QString("background:%1;color:%2;border-radius:11px;padding:3px 10px;font-size:11px;font-weight:bold;").arg(s.first, s.second);
}

const char *const STYLE_TABLE_DEVIS = R"(
QTableWidget { background:white; border:1px solid #EAE2D5; border-radius:16px; gridline-color:transparent;
               color:#16363A; font-size:13px; }
QTableWidget::item { border-bottom:1px solid #EAE2D5; padding:4px; }
QTableWidget::item:hover { background:#FAF6EF; }
QHeaderView::section { background:#F3EDE3; color:#13878A; font-weight:bold; font-size:12px; border:none; padding:8px; }
QToolButton { background:transparent; border:none; border-radius:8px; padding:4px; }
QToolButton:hover { background:#F3EDE3; }
QLabel#chiffre { background:white; border:1px solid #EAE2D5; border-radius:14px; padding:10px 16px; color:#16363A; font-size:13px; }
)";

} // namespace

namespace DevisUi {
QFrame *fenetreDocument(QDialog &f, const QString &titre, int largeur, int hauteur, QWidget *parent)
{
    return preparerDialogue(f, titre, largeur, hauteur, parent);
}
} // namespace DevisUi

#ifdef AVEC_COMMANDE

//  LISTE DES DEVIS (page Produits, bouton « Devis »)
void MainWindow::ouvrirListeDevis()
{
    if (!Droits::exiger(this, "commande", Droits::Modifier)) return;
    if (m_pageForm) fermerFormulaire();
    Devis::preparerBase();
    QFrame *page = ouvrirPage(true);
    page->setStyleSheet(QString(STYLE_FORMULAIRE) + STYLE_TABLE_DEVIS);
    QPointer<QFrame> garde(page);

    auto *btnNouveau = creerBouton("+  Nouveau devis", "enregistrerBas");
    auto *btnRetour = creerBouton("←  Retour au catalogue", "annulerBas");
    auto *filtre = new QComboBox;
    filtre->addItems({"Tous les devis", "En attente de réponse", "Confirmés", "Refusés", "Brouillons"});
    filtre->setMinimumWidth(220);

    auto *chiffres = new QHBoxLayout;
    chiffres->setSpacing(12);
    QLabel *cAttente = new QLabel, *cConfirmes = new QLabel, *cRefuses = new QLabel, *cMontant = new QLabel;
    for (QLabel *l : {cAttente, cConfirmes, cRefuses, cMontant}) {
        l->setObjectName("chiffre");
        l->setTextFormat(Qt::RichText);
        chiffres->addWidget(l, 1);
    }

    auto *table = new QTableWidget(0, 8);
    table->setHorizontalHeaderLabels({"Devis", "Client", "Date", "Articles", "Total", "Statut", "Commande", "Actions"});
    table->verticalHeader()->setVisible(false);
    table->verticalHeader()->setDefaultSectionSize(54);
    table->setShowGrid(false);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setFocusPolicy(Qt::NoFocus);
    table->setMouseTracking(true);
    QHeaderView *h = table->horizontalHeader();
    h->setSectionResizeMode(QHeaderView::Interactive);
    h->setSectionResizeMode(3, QHeaderView::Stretch);
    const int largeurs[] = {90, 170, 120, 0, 120, 110, 100, 150};
    for (int c = 0; c < 8; ++c)
        if (largeurs[c]) table->setColumnWidth(c, largeurs[c]);
    h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    auto *aide = new QLabel("Le client reçoit le devis par e-mail avec « Confirmer » / « Refuser ». S'il répond par "
                            "téléphone ou par e-mail, utilisez le menu ⋯ de la ligne. Un devis confirmé devient une commande.");
    aide->setObjectName("texte");
    aide->setWordWrap(true);

    auto *haut = new QHBoxLayout;
    haut->addWidget(filtre);
    haut->addWidget(aide, 1);

    auto *contenu = new QWidget;
    auto *pile = new QVBoxLayout(contenu);
    pile->setContentsMargins(28, 20, 24, 20);
    pile->setSpacing(14);
    pile->addLayout(chiffres);
    pile->addLayout(haut);
    pile->addWidget(table, 1);

    auto *valeurBas = new QLabel;
    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(creerEntete("Devis", "Devis envoyés aux clients : réponse, confirmation, commande créée.",
                                     QString()));
    principal->addWidget(contenu, 1);
    principal->addWidget(creerBarreBas("MONTANT CONFIRMÉ", valeurBas, {btnRetour, btnNouveau}));

    auto rafraichir = std::make_shared<std::function<void()>>();
    *rafraichir = [=]() {
        if (!garde) return;
        const QList<Devis> tous = Devis::lister();
        int attente = 0, confirmes = 0, refuses = 0;
        double montant = 0, montantAttente = 0;
        for (const Devis &d : tous) {
            if (d.statut == "Envoyé" && !d.expire()) { ++attente; montantAttente += d.total(); }
            if (d.statut == "Confirmé") { ++confirmes; montant += d.total(); }
            if (d.statut == "Refusé") ++refuses;
        }
        cAttente->setText(QString("<span style='color:#13878A;font-size:20px;font-weight:bold;'>%1</span><br>en attente de réponse · %2 DT")
                              .arg(attente).arg(dt3(montantAttente)));
        cConfirmes->setText(QString("<span style='color:#13878A;font-size:20px;font-weight:bold;'>%1</span><br>confirmé(s) → commandes").arg(confirmes));
        cRefuses->setText(QString("<span style='color:#B4432F;font-size:20px;font-weight:bold;'>%1</span><br>refusé(s)").arg(refuses));
        const int envoyes = attente + confirmes + refuses;
        cMontant->setText(QString("<span style='color:#13878A;font-size:20px;font-weight:bold;'>%1 %</span><br>taux de confirmation")
                              .arg(envoyes ? qRound(100.0 * confirmes / envoyes) : 0));
        valeurBas->setText(dt3(montant) + " DT");

        table->clearSpans();
        table->setRowCount(0);
        for (const Devis &d : tous) {
            const QString s = d.statutAffiche();
            const int f = filtre->currentIndex();
            if ((f == 1 && s != "Envoyé") || (f == 2 && s != "Confirmé") || (f == 3 && s != "Refusé")
                || (f == 4 && s != "Brouillon"))
                continue;
            const int r = table->rowCount();
            table->insertRow(r);
            auto *num = new QTableWidgetItem(d.numero);
            QFont fb = num->font();
            fb.setBold(true);
            num->setFont(fb);
            num->setForeground(QColor("#13878A"));
            table->setItem(r, 0, num);
            table->setItem(r, 1, new QTableWidgetItem(d.client));
            table->setItem(r, 2, new QTableWidgetItem(d.date.toString("dd/MM/yyyy HH:mm")));
            auto *art = new QTableWidgetItem(QString("%1 paquet(s) · %2").arg(d.totalPaquets()).arg(d.resumeArticles()));
            art->setToolTip(d.resumeArticles());
            table->setItem(r, 3, art);
            auto *tot = new QTableWidgetItem(dt3(d.total()) + " DT");
            tot->setFont(fb);
            table->setItem(r, 4, tot);
            auto *badge = new QLabel(s);
            badge->setStyleSheet(styleBadge(s));
            if (s == "Confirmé" || s == "Refusé")
                badge->setToolTip(QString("%1 %2%3").arg(s, d.canal.isEmpty() ? QString() : "par " + d.canal.toLower(),
                                                         d.dateReponse.isValid() ? " le " + d.dateReponse.toString("dd/MM/yyyy HH:mm") : QString()));
            auto *cb = new QWidget;
            auto *lb = new QHBoxLayout(cb);
            lb->setContentsMargins(6, 0, 6, 0);
            lb->addWidget(badge);
            lb->addStretch();
            table->setCellWidget(r, 5, cb);
            table->setItem(r, 6, new QTableWidgetItem(d.idCommande.isEmpty() ? QString("—") : d.idCommande));

            // actions : ouvrir, imprimer / envoyer, menu ⋯
            auto *actions = new QWidget;
            auto *la = new QHBoxLayout(actions);
            la->setContentsMargins(4, 0, 4, 0);
            la->setSpacing(2);
            const QString numero = d.numero;
            const bool modifiable = d.statut == "Brouillon" || d.statut == "Envoyé";
            auto *voir = new QToolButton;
            voir->setIcon(QIcon(modifiable ? ":/icons/c_edit.png" : ":/icons/c_eye.png"));
            voir->setToolTip(modifiable ? "Ouvrir / modifier le devis" : "Voir le devis");
            auto *imp = new QToolButton;
            imp->setIcon(QIcon(":/icons/e_printer_teal.png"));
            imp->setToolTip("Imprimer / envoyer par e-mail");
            auto *plus = new QToolButton;
            plus->setText("⋯");
            plus->setStyleSheet("font-size:18px;font-weight:bold;color:#13878A;");
            plus->setToolTip("Réponse du client, commande, supprimer");
            for (QToolButton *b : {voir, imp, plus}) {
                b->setCursor(Qt::PointingHandCursor);
                b->setIconSize(QSize(17, 17));
                la->addWidget(b);
            }
            la->addStretch();
            table->setCellWidget(r, 7, actions);
            connect(voir, &QToolButton::clicked, page, [this, numero, modifiable, rafraichir] {
                if (modifiable) editerDevis(numero);
                else imprimerDevis(numero);
                (*rafraichir)();
            });
            connect(imp, &QToolButton::clicked, page, [this, numero, rafraichir] {
                imprimerDevis(numero);
                (*rafraichir)();
            });
            connect(plus, &QToolButton::clicked, page, [this, plus, d, rafraichir] {
                QMenu menu(plus);
                Dialogue::paletteClaire(&menu);
                const bool attend = d.statut == "Envoyé" || d.statut == "Brouillon";
                QAction *ok = menu.addAction(DevisUi::iconeQt("ok", "#13878A"), "Confirmé par le client (téléphone / e-mail)");
                QAction *non = menu.addAction(DevisUi::iconeQt("non", "#B4432F"), "Refusé par le client");
                ok->setEnabled(attend);
                non->setEnabled(attend);
                menu.addSeparator();
                QAction *renvoyer = menu.addAction(DevisUi::iconeQt("mail", "#13878A"), "Envoyer à nouveau par e-mail");
                renvoyer->setEnabled(attend && mailValide(d.email));
                QAction *cmd = menu.addAction(d.idCommande.isEmpty() ? QString("Voir la commande")
                                                                     : "Voir la commande " + d.idCommande);
                cmd->setEnabled(!d.idCommande.isEmpty());
                menu.addSeparator();
                QAction *suppr = menu.addAction("Supprimer le devis");
                suppr->setEnabled(d.statut != "Confirmé");
                QAction *choix = menu.exec(plus->mapToGlobal(QPoint(0, plus->height())));
                if (!choix) return;
                if (choix == ok) repondreDevis(d.numero, true);
                else if (choix == non) repondreDevis(d.numero, false);
                else if (choix == renvoyer) envoyerDevis(d.numero);
                else if (choix == cmd) {
                    NotificationApp n;
                    n.module = "commandes";
                    n.cible = d.idCommande;
                    fermerFormulaire();
                    ouvrirNotification(n);
                    return;
                } else if (choix == suppr) {
                    if (!Dialogue::confirmer(this, "Supprimer le devis",
                                              QString("Supprimer le devis <b>%1</b> de <b>%2</b> ?").arg(d.numero, d.client.toHtmlEscaped()),
                                              "Supprimer", true))
                        return;
                    QString err;
                    if (!Devis::supprimer(d.numero, &err)) Dialogue::message(this, "Devis", err, "alerte");
                }
                (*rafraichir)();
            });
        }
        if (table->rowCount() == 0) {
            table->insertRow(0);
            auto *vide = new QTableWidgetItem(tous.isEmpty() ? QString("Aucun devis pour le moment : « + Nouveau devis » pour commencer.")
                                                            : QString("Aucun devis dans ce filtre."));
            vide->setForeground(QColor("#5AA29B"));
            table->setItem(0, 0, vide);
            table->setSpan(0, 0, 1, 8);
        }
    };
    m_rafraichirDevis = [garde, rafraichir] { if (garde) (*rafraichir)(); };
    connect(filtre, &QComboBox::currentIndexChanged, page, [rafraichir] { (*rafraichir)(); });
    connect(btnRetour, &QPushButton::clicked, this, [this] {
        m_rafraichirDevis = nullptr;
        fermerFormulaire();
    });
    connect(btnNouveau, &QPushButton::clicked, page, [this, rafraichir] {
        editerDevis();
        (*rafraichir)();
    });
    styleFusion(page);
    (*rafraichir)();
}

//  FENÊTRE DU DEVIS : client (coordonnées remplies seules), articles, remise -> total
void MainWindow::editerDevis(const QString &numero, int idProduit, const QString &couleurCode)
{
    if (!Droits::exiger(this, "commande", Droits::Modifier)) return;
    Devis::preparerBase();
    auto devis = std::make_shared<Devis>();
    const bool existant = !numero.isEmpty() && devis->charger(numero);
    if (existant && devis->statut != "Brouillon" && devis->statut != "Envoyé") {
        imprimerDevis(numero);                       // confirmé / refusé : lecture seule
        return;
    }
    if (!existant) {
        devis->date = QDateTime::currentDateTime();
        devis->dateLivraison = QDate::currentDate().addDays(7);
    }
    const QList<Produit> produits = Produit::lister();
    QHash<int, Produit> parId;
    for (const Produit &p : produits) parId.insert(p.id(), p);
    const QList<ClientDevis> clients = Devis::clients();

    QDialog fenetre(this);
    QFrame *page = preparerDialogue(fenetre, existant ? "Devis " + devis->numero : "Nouveau devis", 1240, 860, this);
    const QString numeroAffiche = existant ? devis->numero : Devis::prochainNumero();

    // ---------- Carte Client ----------
    auto *client = new QComboBox;
    client->addItem("Choisir un client…", QString());
    for (const ClientDevis &c : clients) client->addItem(c.nom, c.id);
    client->setMinimumWidth(240);
    auto *email = new QLineEdit;
    email->setPlaceholderText("adresse@exemple.tn");
    auto *tel = new QLineEdit;
    tel->setPlaceholderText("Téléphone");
    auto *adresse = new QLineEdit;
    adresse->setPlaceholderText("Adresse de livraison");
    auto *infoClient = new QLabel;
    infoClient->setObjectName("infoCarte");
    auto *carteClient = creerCarte("Client", infoClient);
    auto *grilleClient = new QGridLayout;
    grilleClient->setHorizontalSpacing(14);
    grilleClient->addWidget(creerChamp("Client", client), 0, 0);
    grilleClient->addWidget(creerChamp("E-mail", email), 0, 1);
    grilleClient->addWidget(creerChamp("Téléphone", tel), 0, 2);
    grilleClient->addWidget(creerChamp("Adresse de livraison", adresse), 0, 3);
    grilleClient->setColumnStretch(0, 3);
    grilleClient->setColumnStretch(1, 3);
    grilleClient->setColumnStretch(2, 2);
    grilleClient->setColumnStretch(3, 3);
    corpsCarte(carteClient)->addLayout(grilleClient);

    // ---------- Carte Articles ----------
    auto *btnAjouter = new QPushButton("+  Ajouter un article");
    btnAjouter->setObjectName("secondaire");
    btnAjouter->setCursor(Qt::PointingHandCursor);
    auto *carteArticles = creerCarte("Articles du devis", btnAjouter);
    auto *aideArticles = new QLabel("Produit, couleur et nombre de paquets voulus. Chaque couleur garde son prix d'une pièce "
                                    "et la composition de son paquet.");
    aideArticles->setObjectName("texte");
    aideArticles->setWordWrap(true);
    corpsCarte(carteArticles)->addWidget(aideArticles);
    auto *zoneLignes = new QVBoxLayout;
    zoneLignes->setSpacing(10);
    corpsCarte(carteArticles)->addLayout(zoneLignes);

    // ---------- Carte Remise et livraison ----------
    auto *remise = new QDoubleSpinBox;
    remise->setDecimals(3);
    remise->setRange(0, 999999);
    remise->setMinimumWidth(140);
    auto *typeRemise = new QComboBox;
    typeRemise->addItems({"%", "DT"});
    typeRemise->setFixedWidth(90);
    auto *dateLivraison = new QDateEdit;
    dateLivraison->setCalendarPopup(true);
    dateLivraison->setDisplayFormat("dd/MM/yyyy");
    dateLivraison->setMinimumDate(QDate::currentDate());
    auto *validite = new QSpinBox;
    validite->setRange(1, 90);
    validite->setSuffix(" jours");
    validite->setValue(Devis::JOURS_VALIDITE);
    auto *note = new QTextEdit;
    note->setPlaceholderText("Note pour le client (facultatif)");
    note->setFixedHeight(70);
    auto *carteRemise = creerCarte("Remise, livraison et total");
    auto *grilleRemise = new QGridLayout;
    grilleRemise->setHorizontalSpacing(14);
    auto *ligneRemise = new QWidget;
    auto *lr = new QHBoxLayout(ligneRemise);
    lr->setContentsMargins(0, 0, 0, 0);
    lr->setSpacing(8);
    lr->addWidget(remise, 1);
    lr->addWidget(typeRemise);
    grilleRemise->addWidget(creerChamp("Remise", ligneRemise), 0, 0);
    grilleRemise->addWidget(creerChamp("Livraison souhaitée", dateLivraison), 0, 1);
    grilleRemise->addWidget(creerChamp("Devis valable", validite), 0, 2);
    grilleRemise->addWidget(creerChamp("Note", note), 1, 0, 1, 3);
    auto *recap = new QLabel;
    recap->setObjectName("infoImpression");
    recap->setTextFormat(Qt::RichText);
    recap->setMinimumWidth(320);
    grilleRemise->addWidget(recap, 0, 3, 2, 1);
    grilleRemise->setColumnStretch(0, 2);
    grilleRemise->setColumnStretch(1, 2);
    grilleRemise->setColumnStretch(2, 1);
    grilleRemise->setColumnStretch(3, 3);
    corpsCarte(carteRemise)->addLayout(grilleRemise);
    auto *alerte = new QLabel;
    alerte->setObjectName("infoImpression");
    alerte->setWordWrap(true);
    alerte->setTextFormat(Qt::RichText);
    corpsCarte(carteRemise)->addWidget(alerte);

    // ---------- Lignes ----------
    struct LigneUi {
        QFrame *cadre = nullptr;
        QLabel *vignette = nullptr, *info = nullptr, *prix = nullptr, *montant = nullptr;
        QComboBox *produit = nullptr, *couleur = nullptr;
        QSpinBox *paquets = nullptr;
    };
    auto lignes = std::make_shared<QList<LigneUi>>();
    auto majTotal = std::make_shared<std::function<void()>>();
    auto *totalBas = new QLabel;

    // ligne de l'interface -> ligne du devis
    auto lire = [lignes, parId]() {
        QList<LigneDevis> res;
        for (const LigneUi &u : *lignes) {
            const int id = u.produit->currentData().toInt();
            if (!parId.contains(id)) continue;
            const Produit &p = parId[id];
            const QString code = u.couleur->currentData().toString();
            const Produit::StockCouleur sc = p.stockCouleur(code);
            LigneDevis l;
            l.idProduit = id;
            l.produit = p.nom();
            l.couleurCode = code.toUpper();
            l.couleurNom = u.couleur->currentText();
            l.paquets = u.paquets->value();
            l.prixPiece = sc.prixPiece;
            l.composition = sc.composition;
            l.categorie = p.categorie();
            l.matiere = p.matiere();
            l.typeTissu = p.typeTissu();
            l.saison = p.saison();
            l.image = p.image();
            l.stock = sc.paquets;
            res << l;
        }
        return res;
    };

    auto ajouterLigne = std::make_shared<std::function<void(int, const QString &, int)>>();
    QDialog *dlg = &fenetre;
    *ajouterLigne = [=](int idP, const QString &code, int paquets) {
        LigneUi u;
        u.cadre = new QFrame;
        u.cadre->setObjectName("ligneProduit");
        auto *l = new QHBoxLayout(u.cadre);
        l->setContentsMargins(12, 8, 12, 8);
        l->setSpacing(12);
        u.vignette = new QLabel;
        u.vignette->setFixedSize(46, 56);
        u.produit = new QComboBox;
        u.produit->addItem("Choisir un produit…", 0);
        for (const Produit &p : produits)
            u.produit->addItem(QString("%1  ·  PRD-%2").arg(p.nom()).arg(p.id(), 4, 10, QChar('0')), p.id());
        u.produit->setMinimumWidth(250);
        u.couleur = new QComboBox;
        u.couleur->setMinimumWidth(150);
        u.info = new QLabel;
        u.info->setObjectName("libelle");
        u.info->setTextFormat(Qt::RichText);
        u.info->setWordWrap(true);
        u.paquets = new QSpinBox;
        u.paquets->setRange(1, 9999);
        u.paquets->setValue(qMax(1, paquets));
        u.paquets->setSuffix(" paquet(s)");
        u.paquets->setMinimumWidth(140);
        u.prix = new QLabel;
        u.prix->setObjectName("libelle");
        u.prix->setTextFormat(Qt::RichText);
        u.prix->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        u.prix->setMinimumWidth(120);
        u.montant = new QLabel;
        u.montant->setObjectName("totalLigne");
        u.montant->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        u.montant->setMinimumWidth(130);
        auto *retirer = new QToolButton;
        retirer->setText("✕");
        retirer->setToolTip("Retirer cette ligne");
        retirer->setCursor(Qt::PointingHandCursor);
        retirer->setStyleSheet("QToolButton{color:#B4432F;font-size:15px;font-weight:bold;border:none;background:transparent;}"
                               "QToolButton:hover{background:#F6E1DA;border-radius:8px;}");
        auto *colProduit = new QVBoxLayout;
        colProduit->setSpacing(4);
        auto *haut = new QHBoxLayout;
        haut->setSpacing(8);
        haut->addWidget(u.produit, 3);
        haut->addWidget(u.couleur, 2);
        colProduit->addLayout(haut);
        colProduit->addWidget(u.info);
        l->addWidget(u.vignette, 0, Qt::AlignTop);
        l->addLayout(colProduit, 1);
        l->addWidget(u.paquets, 0, Qt::AlignTop);
        l->addWidget(u.prix, 0, Qt::AlignTop);
        l->addWidget(u.montant, 0, Qt::AlignTop);
        l->addWidget(retirer, 0, Qt::AlignTop);
        zoneLignes->addWidget(u.cadre);
        lignes->append(u);

        QComboBox *cbProduit = u.produit, *cbCouleur = u.couleur;
        QFrame *cadre = u.cadre;
        // produit choisi : ses couleurs
        connect(cbProduit, &QComboBox::currentIndexChanged, dlg, [=](int) {
            const QSignalBlocker bloque(cbCouleur);
            cbCouleur->clear();
            const int id = cbProduit->currentData().toInt();
            if (parId.contains(id))
                for (const Produit::Couleur &c : parId[id].couleursDisponibles())
                    cbCouleur->addItem(QIcon(rond(c.second)), c.first, c.second.toUpper());
            (*majTotal)();
        });
        connect(cbCouleur, &QComboBox::currentIndexChanged, dlg, [=](int) { (*majTotal)(); });
        connect(u.paquets, &QSpinBox::valueChanged, dlg, [=](int) { (*majTotal)(); });
        connect(retirer, &QToolButton::clicked, dlg, [=]() {
            for (int i = 0; i < lignes->size(); ++i)
                if ((*lignes)[i].cadre == cadre) {
                    lignes->removeAt(i);
                    break;
                }
            cadre->deleteLater();
            QTimer::singleShot(0, dlg, [=] { (*majTotal)(); });
        });
        if (idP > 0) {
            const int i = cbProduit->findData(idP);
            if (i >= 0) cbProduit->setCurrentIndex(i);
            const int j = cbCouleur->findData(code.toUpper());
            if (j >= 0) cbCouleur->setCurrentIndex(j);
        }
        styleFusion(u.cadre);
        (*majTotal)();
    };

    // recalcul : chaque ligne, sous-total, remise, total, alerte de stock
    *majTotal = [=]() {
        Devis d;
        d.lignes = lire();
        d.remise = remise->value();
        d.remiseEnPourcent = typeRemise->currentIndex() == 0;
        int k = 0;
        QStringList manques;
        for (const LigneUi &u : *lignes) {
            const int id = u.produit->currentData().toInt();
            if (!parId.contains(id)) {
                u.vignette->setPixmap(vignetteArrondie(QImage(":/icons/placeholder.png"), 46, 56));
                u.info->setText("<span style='color:#5AA29B;'>Choisissez le produit puis la couleur</span>");
                u.prix->setText(QString());
                u.montant->setText("—");
                continue;
            }
            const LigneDevis &l = d.lignes.value(k++);
            u.vignette->setPixmap(vignetteArrondie(DevisUi::photoCouleur(l.idProduit, l.couleurCode), 46, 56));
            const QString stock = l.stock <= 0 ? QString("<span style='color:#B4432F;'><b>Rupture</b></span>")
                                               : QString("<b>%1</b> en stock").arg(l.stock);
            QString texte = QString("%1 pièces / paquet : %2 · %3").arg(l.piecesParPaquet()).arg(compoLisible(l.composition, " "), stock);
            if (l.manque() > 0) {
                texte += QString(" · <span style='color:#E2712B;'><b>%1 à fabriquer</b></span>").arg(l.manque());
                manques << QString("%1 (%2) : %3 voulu(s), %4 en stock").arg(l.produit.toHtmlEscaped(), l.couleurNom.toHtmlEscaped())
                               .arg(l.paquets).arg(l.stock);
            }
            u.info->setText(texte);
            u.prix->setText(QString("<span style='color:#4B6461;'>%1 DT<br>le paquet</span>").arg(dt3(l.prixPaquet())));
            u.montant->setText(dt3(l.montant()) + " DT");
        }
        QString r = QString("<table width='100%' cellspacing='0' cellpadding='3'>"
                            "<tr><td>Sous-total · %1 paquet(s) · %2 pièces</td><td align='right'><b>%3 DT</b></td></tr>")
                        .arg(d.totalPaquets()).arg(d.totalPieces()).arg(dt3(d.sousTotal()));
        if (d.montantRemise() > 0)
            r += QString("<tr><td style='color:#13878A;'>Remise%1</td><td align='right' style='color:#13878A;'><b>− %2 DT</b></td></tr>")
                     .arg(d.remiseEnPourcent ? QString(" %1 %").arg(QLocale(QLocale::French).toString(d.remise, 'f', 2))
                                             : QString(" (%1 %)").arg(QLocale(QLocale::French).toString(d.remisePourcent(), 'f', 2)))
                     .arg(dt3(d.montantRemise()));
        r += QString("<tr><td style='font-size:15px;'><b>Total à payer</b></td>"
                     "<td align='right' style='font-size:17px;color:#13878A;'><b>%1 DT</b></td></tr></table>").arg(dt3(d.total()));
        recap->setText(r);
        totalBas->setText(dt3(d.total()) + " DT");
        alerte->setVisible(!manques.isEmpty());
        alerte->setText("<span style='color:#B9561A;'><b>Stock insuffisant</b> — " + manques.join(" · ")
                        + ".<br>Le devis reste possible : à la confirmation, la commande affichera « Fabriquer » "
                          "pour lancer un ordre de fabrication à l'atelier.</span>");
    };

    // client choisi : e-mail, téléphone, adresse, remise fidélité proposée
    connect(client, &QComboBox::currentIndexChanged, &fenetre, [=](int) {
        const QString id = client->currentData().toString();
        if (id.isEmpty()) {
            infoClient->clear();
            return;
        }
        for (const ClientDevis &c : clients)
            if (c.id == id) {
                email->setText(c.email);
                tel->setText(c.tel);
                adresse->setText(c.ville);
            }
        const FideliteClient f = Commande::fideliteClient(id);
        infoClient->setText(QString("Client %1 · %2 commande(s) livrée(s)%3")
                                .arg(f.niveau).arg(f.nbCommandes)
                                .arg(f.remise() > 0 ? QString(" · remise fidélité %1 % proposée").arg(f.remise()) : QString()));
        if (f.remise() > 0 && remise->value() == 0 && typeRemise->currentIndex() == 0) remise->setValue(f.remise());
    });
    connect(remise, &QDoubleSpinBox::valueChanged, &fenetre, [=](double) { (*majTotal)(); });
    connect(typeRemise, &QComboBox::currentIndexChanged, &fenetre, [=](int i) {
        remise->setSuffix(i == 0 ? " %" : " DT");
        remise->setDecimals(i == 0 ? 2 : 3);
        remise->setMaximum(i == 0 ? 100 : 999999);
        (*majTotal)();
    });
    connect(btnAjouter, &QPushButton::clicked, &fenetre, [=]() { (*ajouterLigne)(0, QString(), 1); });

    // ---------- Valeurs de départ ----------
    remise->setSuffix(" %");
    remise->setDecimals(2);
    remise->setMaximum(100);
    if (existant) {
        const int i = client->findData(devis->idClient);
        {
            const QSignalBlocker b(client);
            client->setCurrentIndex(i >= 0 ? i : 0);
        }
        email->setText(devis->email);
        tel->setText(devis->tel);
        adresse->setText(devis->adresse);
        typeRemise->setCurrentIndex(devis->remiseEnPourcent ? 0 : 1);
        remise->setValue(devis->remise);
        if (devis->dateLivraison.isValid()) dateLivraison->setDate(qMax(devis->dateLivraison, QDate::currentDate()));
        validite->setValue(qBound(1, int(devis->date.date().daysTo(devis->validite)), 90));
        note->setPlainText(devis->note);
        for (const LigneDevis &l : devis->lignes) (*ajouterLigne)(l.idProduit, l.couleurCode, l.paquets);
    } else {
        dateLivraison->setDate(devis->dateLivraison);
        (*ajouterLigne)(idProduit, couleurCode, 1);
    }
    if (lignes->isEmpty()) (*ajouterLigne)(0, QString(), 1);

    // ---------- Mise en page ----------
    auto *contenu = new QWidget;
    auto *pile = new QVBoxLayout(contenu);
    pile->setContentsMargins(28, 20, 24, 20);
    pile->setSpacing(18);
    pile->addWidget(carteClient);
    pile->addWidget(carteArticles);
    pile->addWidget(carteRemise);
    pile->addStretch();
    auto *btnAnnuler = creerBouton("Annuler", "annulerBas");
    auto *btnEnregistrer = creerBouton("Enregistrer", "annulerBas");
    auto *btnImprimer = creerBouton("Imprimer / envoyer  →", "enregistrerBas");
    btnImprimer->setDefault(true);
    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(creerEntete(existant ? "Devis " + devis->numero : "Nouveau devis",
                                     "Choisissez le client : ses coordonnées se remplissent seules. Ajoutez les articles, "
                                     "la remise recalcule le total.",
                                     numeroAffiche));
    principal->addWidget(creerDefilement(contenu), 1);
    principal->addWidget(creerBarreBas("TOTAL DU DEVIS", totalBas, {btnAnnuler, btnEnregistrer, btnImprimer}));
    connect(btnAnnuler, &QPushButton::clicked, &fenetre, &QDialog::reject);

    QString enregistre;   // numéro enregistré (pour l'impression)
    auto enregistrer = [&]() -> bool {
        Devis d = *devis;
        d.idClient = client->currentData().toString();
        d.client = d.idClient.isEmpty() ? QString() : client->currentText();
        d.email = email->text().trimmed();
        d.tel = tel->text().trimmed();
        d.adresse = adresse->text().trimmed();
        d.lignes = lire();
        d.remise = remise->value();
        d.remiseEnPourcent = typeRemise->currentIndex() == 0;
        d.dateLivraison = dateLivraison->date();
        if (!existant) d.date = QDateTime::currentDateTime();
        d.validite = d.date.date().addDays(validite->value());
        d.note = note->toPlainText().trimmed();
        if (lignes->size() != d.lignes.size()) {
            Dialogue::message(&fenetre, "Devis", "Choisissez le produit de chaque ligne (ou retirez la ligne vide).", "alerte");
            return false;
        }
        QString err;
        if (!d.enregistrer(&err)) {
            Dialogue::message(&fenetre, "Devis", err.toHtmlEscaped(), "alerte");
            return false;
        }
        *devis = d;
        enregistre = d.numero;
        return true;
    };
    connect(btnEnregistrer, &QPushButton::clicked, &fenetre, [&]() {
        if (!enregistrer()) return;
        Dialogue::message(&fenetre, "Devis enregistré",
                           QString("Le devis <b>%1</b> est enregistré (%2). Vous pourrez l'imprimer et l'envoyer depuis la "
                                   "liste des devis.").arg(enregistre, devis->statut.toLower()),
                           "succes");
        fenetre.done(2);
    });
    bool imprimer = false;
    connect(btnImprimer, &QPushButton::clicked, &fenetre, [&]() {
        if (!enregistrer()) return;
        imprimer = true;
        fenetre.accept();
    });
    styleFusion(page);
    fenetre.exec();
    if (imprimer && !enregistre.isEmpty()) imprimerDevis(enregistre);
    if (m_rafraichirDevis) m_rafraichirDevis();
}

//  IMPRESSION + ENVOI DU DEVIS
void MainWindow::imprimerDevis(const QString &numero)
{
    Devis d;
    if (!d.charger(numero)) {
        Dialogue::message(this, "Devis", "Ce devis n'existe plus.", "alerte");
        return;
    }
    const bool repondu = d.statut == "Confirmé" || d.statut == "Refusé";
    const QString lien = repondu ? QString() : ServeurSuivi::instance().lienDevis(numero);

    QDialog impression(this);
    QFrame *page = preparerDialogue(impression, "Devis " + numero, 1240, 880, this);
    auto *envoyer = new QCheckBox(mailValide(d.email) ? QString("Envoyer aussi par e-mail à %1").arg(d.email)
                                                      : QString("Pas d'e-mail valide pour ce client"));
    envoyer->setChecked(mailValide(d.email) && !repondu);
    envoyer->setEnabled(mailValide(d.email) && !repondu);
    auto *infoMail = new QLabel;
    infoMail->setObjectName("infoImpression");
    infoMail->setWordWrap(true);
    infoMail->setTextFormat(Qt::RichText);
    if (repondu)
        infoMail->setText(QString("Devis <b>%1</b>%2 : il n'est plus envoyé au client.")
                              .arg(d.statut.toLower(), d.idCommande.isEmpty() ? QString() : " (commande " + d.idCommande + ")"));
    else if (lien.isEmpty())
        infoMail->setText("Serveur de suivi arrêté : l'e-mail part sans les boutons Confirmer / Refuser ; le client répond "
                          "par e-mail ou par téléphone.");
    else if (!ServeurSuivi::instance().estPublic())
        infoMail->setText("Le PDF est joint avec les boutons <b>Confirmer</b> / <b>Refuser</b>.<br><span style='color:#B9561A;'>"
                          "Sans adresse internet (cloudflared.exe ou suivi_url.txt), le lien ne marche que sur le Wi-Fi de "
                          "la boutique.</span>");
    else
        infoMail->setText("Le PDF est joint avec les boutons <b>Confirmer</b> / <b>Refuser</b> : la réponse du client arrive "
                          "dans les notifications.");
    auto *btnSeul = new QPushButton("  Envoyer par e-mail");
    btnSeul->setIcon(DevisUi::iconeQt("mail", "#13878A"));
    btnSeul->setToolTip("Envoyer le devis (PDF + Confirmer / Refuser) sans l'imprimer");
    btnSeul->setObjectName("secondaire");
    btnSeul->setCursor(Qt::PointingHandCursor);
    btnSeul->setVisible(envoyer->isEnabled());

    auto creer = [d, lien](QString *resume) -> std::shared_ptr<DocumentImprimable> {
        auto doc = std::make_shared<DevisImprimable>(d, lien);
        *resume = QString("<b>%1</b> · %2<br>%3 article(s) · %4 paquet(s)<br>Total : <b style='color:#13878A;'>%5 DT</b>")
                      .arg(d.numero, d.client.toHtmlEscaped()).arg(d.lignes.size()).arg(d.totalPaquets()).arg(dt3(d.total()));
        return doc;
    };
    QString nom = d.client.toLower();
    nom.replace(QRegularExpression("[^a-z0-9]+"), "_");
    auto *calcul = new QLabel(DevisUi::calculTexteRiche(d.lignes, d.sousTotal(), remiseTexte(d).mid(7), d.montantRemise(),
                                                        d.total()));
    calcul->setObjectName("infoImpression");
    calcul->setTextFormat(Qt::RichText);
    calcul->setWordWrap(true);
    auto *btnLien = new QPushButton("  Lien pour le téléphone");
    btnLien->setObjectName("secondaire");
    btnLien->setIcon(DevisUi::iconeQt("telephone", "#13878A"));
    btnLien->setCursor(Qt::PointingHandCursor);
    btnLien->setVisible(!repondu && !ServeurSuivi::instance().estPublic());
    connect(btnLien, &QPushButton::clicked, &impression, [this] { configurerLienTelephone(); });
    pageImpression(page, "Devis " + numero, d.client + " · aperçu, PDF / PNG / imprimante, envoi par e-mail", d.statutAffiche(),
                   {calcul, envoyer, infoMail, btnSeul, btnLien}, creer, "devis_" + numero + "_" + nom,
                   [&impression]() { impression.accept(); });
    bool annule = false;
    for (QPushButton *b : page->findChildren<QPushButton *>())
        if (Langue::texteOriginal(b) == "Annuler") connect(b, &QPushButton::clicked, &impression, [&annule]() { annule = true; });
    bool seul = false;
    connect(btnSeul, &QPushButton::clicked, &impression, [&]() {
        seul = true;
        impression.accept();
    });
    impression.exec();
    const bool imprime = !seul && !annule && impression.result() == QDialog::Accepted;
    if (imprime && !repondu) Devis::marquerEnvoye(numero);   // remis au client : en attente de sa réponse
    if (seul || (imprime && envoyer->isChecked())) envoyerDevis(numero);
}

void MainWindow::envoyerDevis(const QString &numero, int attente)
{
    // adresse internet en train de démarrer (cloudflared) : on l'attend (25 s au plus) pour que les boutons
    // de l'e-mail marchent aussi sur le téléphone du client (4G, autre Wi-Fi)
    if (ServeurSuivi::instance().tunnelEnDemarrage() && attente < 25) {
        QTimer::singleShot(1000, this, [this, numero, attente] { envoyerDevis(numero, attente + 1); });
        return;
    }
    Devis d;
    if (!d.charger(numero)) return;
    if (!mailValide(d.email)) {
        Dialogue::message(this, "E-mail non envoyé", QString("Le devis %1 n'a pas d'adresse e-mail valide.").arg(numero), "alerte");
        return;
    }
    const QString lien = ServeurSuivi::instance().lienDevis(numero);
    const QString pdf = DevisUi::dossierDocuments("devis") + "/" + numero + ".pdf";
    QString err;
    if (!DevisImprimable(d, lien).exporterPdf(pdf, 1, &err)) {
        Dialogue::message(this, "E-mail non envoyé", err, "alerte");
        return;
    }
    const QString client = d.client, adresseMail = d.email;
    MailLivraison::envoyerMessage(this, d.email, DevisUi::sujetMailDevis(d), DevisUi::corpsMailDevis(d, lien), pdf,
                                  QString("devis_%1.pdf").arg(numero), DevisUi::iconesMail(),
                                  [this, numero, client, adresseMail](bool ok, const QString &erreur) {
        if (!ok) {
            Dialogue::message(this, "E-mail non envoyé",
                               QString("Le devis %1 n'a pas pu être envoyé à %2 :<br>%3").arg(numero, adresseMail, erreur.toHtmlEscaped()),
                               "alerte");
            return;
        }
        Devis::marquerEnvoye(numero);
        if (m_centreNotifs) {
            NotificationApp n;
            n.cle = "devis-envoye-" + numero + "-" + QString::number(QDateTime::currentSecsSinceEpoch());
            n.categorie = "commande";
            n.titre = QString("Devis %1 envoyé").arg(numero);
            n.message = QString("%1 (%2) a reçu le devis : en attente de sa réponse").arg(client, adresseMail);
            n.module = "devis";
            n.cible = numero;
            m_centreNotifs->ajouter(n);
        }
        if (m_rafraichirDevis) m_rafraichirDevis();
    });
}

//  RÉPONSE DU CLIENT
void MainWindow::repondreDevis(const QString &numero, bool confirme)
{
    Devis d;
    if (!d.charger(numero)) return;
    // fenêtre commune (design/fenetres.cpp) : 0 = Annuler, 1 = Par téléphone, 2 = Par e-mail
    const int rep = Fenetre::choisir(this, confirme ? "Devis confirmé" : "Devis refusé",
                                     confirme ? QString("%1 confirme le devis %2 (%3 DT) ?\n\nLe devis devient une commande et le stock est vérifié.")
                                                    .arg(d.client, numero, dt3(d.total()))
                                              : QString("%1 refuse le devis %2 ?").arg(d.client, numero),
                                     {"Annuler", "Par téléphone", "Par e-mail"}, Fenetre::Question, 2,
                                     "Comment le client a-t-il répondu ?");
    if (rep != 1 && rep != 2) return;
    const QString canal = rep == 1 ? "Téléphone" : "E-mail";
    QString err, idCommande;
    if (confirme) {
        if (!Devis::confirmer(numero, canal, &idCommande, &err)) {
            Dialogue::message(this, "Devis", err.toHtmlEscaped(), "alerte");
            return;
        }
        annoncerCommandeDevis(numero, idCommande, false);
    } else {
        if (!Devis::refuser(numero, canal, &err)) {
            Dialogue::message(this, "Devis", err.toHtmlEscaped(), "alerte");
            return;
        }
    }
    if (m_rafraichirDevis) m_rafraichirDevis();
}

// le client a cliqué sur le lien de l'e-mail (serveur de suivi)
void MainWindow::reponseDevisRecue(const QString &numero, const QString &evenement)
{
    Devis d;
    if (!d.charger(numero)) return;
    if (evenement == "devis-confirme") {
        annoncerCommandeDevis(numero, d.idCommande, true);
    } else if (m_centreNotifs) {
        NotificationApp n;
        n.cle = "devis-refuse-" + numero;
        n.categorie = "alerte";
        n.titre = QString("Devis %1 refusé").arg(numero);
        n.message = QString("%1 a refusé le devis (%2 DT) depuis le lien de l'e-mail").arg(d.client, dt3(d.total()));
        n.module = "devis";
        n.cible = numero;
        m_centreNotifs->ajouter(n);
    }
    QApplication::alert(this);
    if (m_rafraichirDevis) m_rafraichirDevis();
}

// devis confirmé : notifications (commande créée, « Fabriquer » ou bon de livraison prêt) + e-mail / SMS au client
void MainWindow::annoncerCommandeDevis(const QString &numero, const QString &idCommande, bool parLien)
{
    Devis d;
    d.charger(numero);
    Sons::jouer(Sons::Commande);   // la guirlande est réservée à l'ajout d'une commande (page Commandes)
    const QList<ArticleAFabriquer> manques = Fabrication::articles(idCommande);
    const bool aFabriquer = Fabrication::etat(idCommande) == "A";
    if (m_centreNotifs) {
        NotificationApp n;
        n.cle = "devis-confirme-" + numero;
        n.categorie = "commande";
        n.titre = QString("Devis %1 confirmé : commande %2").arg(numero, idCommande);
        n.message = QString("%1 a confirmé %2 · %3 DT").arg(d.client, parLien ? QString("par le lien de l'e-mail")
                                                                                : "par " + d.canal.toLower(), dt3(d.total()));
        n.module = "commandes";
        n.cible = idCommande;
        m_centreNotifs->ajouter(n);
        NotificationApp s;
        s.date = QDateTime::currentDateTime().addSecs(1);
        if (aFabriquer) {
            s.cle = "fabriquer-" + idCommande;
            s.categorie = "alerte";
            s.titre = QString("Stock insuffisant · %1 : à fabriquer").arg(idCommande);
            s.message = QString("Il manque %1 · cliquez pour lancer la fabrication").arg(Fabrication::resume(manques));
            s.module = "fabriquer";
        } else {
            s.cle = "bl-pret-" + idCommande;
            s.categorie = "livraison";
            s.titre = QString("Bon de livraison prêt · %1").arg(idCommande);
            s.message = QString("Tous les paquets de %1 sont en stock : imprimez le bon de livraison").arg(d.client);
            s.module = "commandes";
        }
        s.cible = idCommande;
        m_centreNotifs->ajouter(s);
    }
    // le client reçoit un SMS ; le BON DE COMMANDE part tout seul par e-mail dès qu'il est prêt :
    //   tout est en stock -> maintenant ; il manque des paquets -> quand l'atelier a tout fabriqué
    Commande c;
    if (c.chercher(idCommande) && m_sms) m_sms->envoyer(c, "ajout");
    if (!aFabriquer) envoyerDocumentVente("bc", idCommande, true);
    if (moduleActif(m_pageCommandes)) afficherCommandes();
    afficherProduits();                              // le stock a changé
    if (!parLien)
        Dialogue::message(this, "Commande créée",
                           QString("Le devis <b>%1</b> est devenu la commande <b>%2</b> (page Commandes).<br><br>%3")
                               .arg(numero, idCommande,
                                    aFabriquer ? QString("<span style='color:#B9561A;'><b>Stock insuffisant</b> : il manque %1.<br>"
                                                         "La commande affiche « Fabriquer » pour lancer l'ordre de fabrication.</span>")
                                                     .arg(Fabrication::resume(manques).toHtmlEscaped())
                                               : QString("Tous les paquets sont en stock : le bon de livraison peut être imprimé.")),
                           aFabriquer ? "alerte" : "succes");
}

//  FABRIQUER : la boutique fabrique ce qui manque dans le stock
void MainWindow::fabriquerCommande(const QString &idCommande)
{
    QList<ArticleAFabriquer> aFaire;
    for (const ArticleAFabriquer &a : Fabrication::articles(idCommande))
        if (a.etat != "P") aFaire << a;
    if (aFaire.isEmpty()) {
        Dialogue::message(this, "Fabriquer", QString("La commande %1 n'a rien à fabriquer.").arg(idCommande));
        return;
    }
    Commande c;
    if (!c.chercher(idCommande)) return;
    QStringList lignes;
    for (const ArticleAFabriquer &a : aFaire)
        lignes << QString("• <b>%1 paquet(s)</b> de %2 <span style='color:%3;'>●</span> %4 — %5 pièces (%6)")
                      .arg(a.paquets).arg(a.produit.toHtmlEscaped(), pastille(a.couleurCode), a.couleurNom.toHtmlEscaped())
                      .arg(a.pieces()).arg(compoLisible(a.composition, " "));
    if (!Dialogue::confirmer(this, "Fabriquer · " + idCommande,
                             QString("Commande <b>%1</b> de <b>%2</b> : il manquait dans le stock<br><br>%3<br><br>"
                                     "Confirmez quand ces paquets sont <b>fabriqués</b> : ils passent dans la commande "
                                     "et le bon de livraison peut être imprimé.")
                                 .arg(idCommande, c.getClient().toHtmlEscaped(), lignes.join("<br>")),
                             "Marquer fabriqué"))
        return;
    QString err;
    const bool ok = Fabrication::lancer(idCommande, &err);
    if (ok && m_centreNotifs) {
        NotificationApp n;
        n.cle = "fabrique-" + idCommande + "-" + QString::number(QDateTime::currentSecsSinceEpoch());
        n.categorie = "commande";
        n.titre = QString("Commande %1 fabriquée").arg(idCommande);
        n.message = QString("%1 : le bon de livraison peut être imprimé").arg(c.getClient());
        n.module = "commandes";
        n.cible = idCommande;
        m_centreNotifs->ajouter(n);
    }
    Dialogue::message(this, "Fabriquer",
                      ok ? QString("La commande <b>%1</b> est complète : le bon de livraison peut être imprimé.").arg(idCommande)
                         : err.toHtmlEscaped(),
                      ok ? "succes" : "alerte");
    if (moduleActif(m_pageCommandes)) afficherCommandes();
}

//  FACTURE : impression (détail de la commande) et envoi par e-mail (après la signature)
void MainWindow::imprimerFacture(const QString &idCommande)
{
    auto essai = std::make_shared<FactureImprimable>(idCommande);
    if (!essai->estValide()) {
        Dialogue::message(this, "Facture", "Commande introuvable.", "alerte");
        return;
    }
    const QString numero = DevisUi::numeroFacture(idCommande);
    QDialog impression(this);
    QFrame *page = preparerDialogue(impression, "Facture " + numero, 1240, 880, this);
    auto *btnMail = new QPushButton("  Envoyer par e-mail");
    btnMail->setIcon(DevisUi::iconeQt("mail", "#13878A"));
    btnMail->setObjectName("secondaire");
    btnMail->setCursor(Qt::PointingHandCursor);
    auto *info = new QLabel(Commande::aSignature(idCommande) ? QString("Signature de réception du client : incluse.")
                                                             : QString("Pas encore de signature du client (lien de suivi ou "
                                                                       "« Faire signer »)."));
    info->setObjectName("infoImpression");
    info->setWordWrap(true);
    auto creer = [idCommande, numero](QString *resume) -> std::shared_ptr<DocumentImprimable> {
        auto doc = std::make_shared<FactureImprimable>(idCommande);
        Commande c;
        c.chercher(idCommande);
        *resume = QString("<b>%1</b> · commande %2<br>%3<br>Net à payer : <b style='color:#13878A;'>%4 DT TTC</b>")
                      .arg(numero, idCommande, c.getClient().toHtmlEscaped(), dt3(ttcDepuisHt(c.getTotal())));
        return doc;
    };
    const CalculVente cv = DevisUi::calculCommande(idCommande);
    auto *calcul = new QLabel(DevisUi::calculTexteRiche(cv.lignes, cv.brut, cv.remise, cv.montantRemise, cv.total));
    calcul->setObjectName("infoImpression");
    calcul->setTextFormat(Qt::RichText);
    calcul->setWordWrap(true);
    // facture d'avoir : retour, erreur, geste commercial (la facture émise ne se modifie jamais)
    auto *btnAvoir = new QPushButton("  Établir un avoir");
    btnAvoir->setIcon(DevisUi::iconeQt("facture", "#E2712B"));
    btnAvoir->setObjectName("secondaire");
    btnAvoir->setCursor(Qt::PointingHandCursor);
    btnAvoir->setToolTip("Facture d'avoir AV-AAAA-NNNN : annule tout ou partie de cette facture\n"
                         "(retour de marchandise, erreur, remise après facture).");
    btnAvoir->setVisible(!::numeroFacture(idCommande, false).isEmpty());
    pageImpression(page, "Facture " + numero, "Commande " + idCommande + " · cachet et signature du client", idCommande,
                   {calcul, info, btnMail, btnAvoir}, creer, "facture_" + numero, [&impression]() { impression.accept(); });
    connect(btnMail, &QPushButton::clicked, &impression, [this, idCommande]() { envoyerFacture(idCommande, false); });
    connect(btnAvoir, &QPushButton::clicked, &impression, [this, idCommande]() { etablirAvoir(idCommande); });
    impression.exec();
}

void MainWindow::envoyerFacture(const QString &idCommande, bool automatique)
{
    FactureImprimable doc(idCommande);
    if (!doc.estValide()) return;
    const QString numero = DevisUi::numeroFacture(idCommande);
    const QString pdf = DevisUi::dossierDocuments("factures") + "/" + numero + ".pdf";
    QString err;
    if (!doc.exporterPdf(pdf, 1, &err)) {
        if (!automatique) Dialogue::message(this, "Facture", err, "alerte");
        return;
    }
    Commande c;
    c.chercher(idCommande);
    if (automatique)
        Commande::journaliser(idCommande, "Facture", QString("Facture %1 faite avec la signature du client").arg(numero));
    const QString mail = Commande::emailClient(c.getIdClient());
    auto notifier = [this, idCommande, numero](const QString &titre, const QString &message, const QString &categorie) {
        if (!m_centreNotifs) return;
        NotificationApp n;
        n.cle = "facture-" + numero + "-" + QString::number(QDateTime::currentSecsSinceEpoch());
        n.categorie = categorie;
        n.titre = titre;
        n.message = message;
        n.module = "commandes";
        n.cible = idCommande;
        m_centreNotifs->ajouter(n);
    };
    if (!mailValide(mail)) {
        notifier(QString("Facture %1 prête").arg(numero),
                 QString("%1 n'a pas d'e-mail : imprimez la facture depuis la commande %2").arg(c.getClient(), idCommande), "commande");
        if (!automatique) Dialogue::message(this, "Facture", QString("%1 n'a pas d'adresse e-mail valide.").arg(c.getClient()), "alerte");
        return;
    }
    const QString client = c.getClient();
    auto fini = [this, notifier, numero, client, mail, automatique, idCommande](bool ok, const QString &erreur) {
        if (ok) {
            notifier(QString("Facture %1 envoyée").arg(numero), QString("%1 a reçu sa facture signée (%2)").arg(client, mail), "commande");
            Commande::journaliser(idCommande, "Facture", QString("Facture %1 envoyée par e-mail (%2)").arg(numero, mail));
        } else {
            notifier(QString("Facture %1 non envoyée").arg(numero), erreur, "alerte");
            if (!automatique) Dialogue::message(this, "Facture", erreur.toHtmlEscaped(), "alerte");
        }
    };
    // reçu animé en haut de l'e-mail : « Payé » ou « À payer » selon la commande (rien si annulée / remboursée)
    const DonneesRecu recu = donneesRecu(c);
    auto envoyer = [this, c, numero, pdf, mail, recu, fini](const QString &gif) {
        QStringList images = DevisUi::iconesMail();
        if (!gif.isEmpty()) images << "recu|" + gif;
        MailLivraison::envoyerMessage(this, mail, QString("Dar el San3aa : votre facture %1").arg(numero),
                                      DevisUi::corpsMailFacture(c, numero, gif.isEmpty() ? QString() : RecuAnime::baliseHtml(recu, ServeurSuivi::instance().lienPaiement(c.getId()))),
                                      pdf, QString("facture_%1.pdf").arg(numero), images, fini);
    };
    const bool anime = recu.paye() || recu.paiement == "À crédit" || recu.paiement == "En attente";
    if (anime && c.getStatut() != "Annulée") RecuAnime::preparer(this, recu, envoyer);
    else envoyer(QString());
}

//  3. BON DE COMMANDE / BON DE LIVRAISON dans l'aperçu commun (dessins du module Commandes)
DocumentCommande::DocumentCommande(const QString &type, const QString &idCommande)
    : m_type(type), m_commande(std::make_shared<Commande>())
{
    m_valide = m_commande->chercher(idCommande);
}

QString DocumentCommande::titreDocument() const
{
    return m_type == "bl" ? "Bon de livraison " + m_commande->getNumLivraison() : "Bon de commande " + m_commande->getId();
}

void DocumentCommande::dessinerPage(QPainter &p, int) const
{
    p.save();
    p.fillRect(QRectF(0, 0, LARGEUR, HAUTEUR), Qt::white);
    if (m_type == "bl") dessinerBonLivraison(p, QSizeF(LARGEUR, HAUTEUR), *m_commande);
    else dessinerBonDeCommande(p, QSizeF(LARGEUR, HAUTEUR), *m_commande);
    p.restore();
}

//  4. DOCUMENTS D'UNE VENTE (la liste des ventes est dans commande/listescommandes.cpp)
//  Page d'un document de la vente (bon de commande, bon de livraison) : aperçu, impression, e-mail
void MainWindow::ouvrirDocumentVente(const QString &type, const QString &idCommande)
{
    Commande c;
    if (!c.chercher(idCommande)) {
        Dialogue::message(this, "Vente", "Commande introuvable.", "alerte");
        return;
    }
    const bool bl = type == "bl";
    const QString titre = bl ? "Bon de livraison " + c.getNumLivraison() : "Bon de commande " + idCommande;
    QDialog impression(this);
    QFrame *page = preparerDialogue(impression, titre, 1240, 880, this);
    const CalculVente cv = DevisUi::calculCommande(idCommande);
    auto *calcul = new QLabel(DevisUi::calculTexteRiche(cv.lignes, cv.brut, cv.remise, cv.montantRemise, cv.total));
    calcul->setObjectName("infoImpression");
    calcul->setTextFormat(Qt::RichText);
    calcul->setWordWrap(true);
    const QString mail = Commande::emailClient(c.getIdClient());
    auto *btnMail = new QPushButton(mailValide(mail) ? QString("  Envoyer par e-mail") : QString("  Pas d'e-mail pour ce client"));
    btnMail->setObjectName("secondaire");
    btnMail->setIcon(DevisUi::iconeQt("mail", "#13878A"));
    btnMail->setCursor(Qt::PointingHandCursor);
    btnMail->setEnabled(mailValide(mail));
    btnMail->setToolTip(mail);
    QList<QWidget *> options = {calcul, btnMail};
    bool expedier = false;
    if (!bl && c.getStatut() == "Préparation" && !Fabrication::attend(idCommande)) {
        auto *btnExpedier = new QPushButton("  Expédier la commande");
        btnExpedier->setObjectName("secondaire");
        btnExpedier->setIcon(DevisUi::iconeQt("camion", "#13878A"));
        btnExpedier->setCursor(Qt::PointingHandCursor);
        btnExpedier->setToolTip("La commande part (« En cours ») : l'étape « Bon de livraison » s'ouvre");
        connect(btnExpedier, &QPushButton::clicked, &impression, [&] {
            expedier = true;
            impression.reject();
        });
        options << btnExpedier;
    }
    connect(btnMail, &QPushButton::clicked, &impression, [this, type, idCommande] { envoyerDocumentVente(type, idCommande); });
    auto creer = [type, idCommande, titre, c](QString *resume) -> std::shared_ptr<DocumentImprimable> {
        *resume = QString("<b>%1</b><br>%2 · %3").arg(titre, c.getClient().toHtmlEscaped(), c.getStatut());
        return std::make_shared<DocumentCommande>(type, idCommande);
    };
    pageImpression(page, titre, c.getClient() + " · aperçu, PDF / PNG / imprimante, envoi par e-mail", idCommande, options,
                   creer, (bl ? "bon_livraison_" : "bon_commande_") + idCommande, [&impression]() { impression.accept(); });
    impression.exec();
    if (expedier) changerStatutCommande(idCommande, "En cours");
}

void MainWindow::envoyerDocumentVente(const QString &type, const QString &idCommande, bool automatique, int attente)
{
    // adresse internet en train de démarrer : on l'attend pour que le lien de suivi marche sur le téléphone
    if (ServeurSuivi::instance().tunnelEnDemarrage() && attente < 90) {
        QTimer::singleShot(1000, this, [this, type, idCommande, automatique, attente] {
            envoyerDocumentVente(type, idCommande, automatique, attente + 1);
        });
        return;
    }
    Commande c;
    if (!c.chercher(idCommande)) return;
    if (automatique && type == "bc" && m_mail) {        // devis confirmé : le même e-mail que toute commande
        m_mail->envoyer(c);
        return;
    }
    const bool bl = type == "bl";
    const QString nom = bl ? c.getNumLivraison() : idCommande;
    const QString document = bl ? "Bon de livraison " + nom : "Bon de commande " + nom;
    auto notifier = [this, idCommande](const QString &titre, const QString &message, const QString &categorie) {
        if (!m_centreNotifs) return;
        NotificationApp n;
        n.cle = "doc-" + idCommande + "-" + QString::number(QDateTime::currentMSecsSinceEpoch());
        n.categorie = categorie;
        n.titre = titre;
        n.message = message;
        n.module = "commandes";
        n.cible = idCommande;
        m_centreNotifs->ajouter(n);
    };
    const QString mail = Commande::emailClient(c.getIdClient());
    if (!mailValide(mail)) {
        if (automatique)
            notifier(document + " prêt", QString("%1 n'a pas d'e-mail : imprimez-le depuis l'onglet Ventes").arg(c.getClient()), "commande");
        else
            Dialogue::message(this, "E-mail non envoyé", QString("%1 n'a pas d'adresse e-mail valide.").arg(c.getClient()), "alerte");
        return;
    }
    const QString pdf = DevisUi::dossierDocuments("documents") + QString("/%1_%2.pdf").arg(bl ? "bon_livraison" : "bon_commande", nom);
    QString err;
    if (!DocumentCommande(type, idCommande).exporterPdf(pdf, 1, &err)) {
        if (automatique) notifier(document + " non envoyé", err, "alerte");
        else Dialogue::message(this, "E-mail non envoyé", err, "alerte");
        return;
    }
    const QString client = c.getClient();
    MailLivraison::envoyerMessage(this, mail, "Dar el San3aa : " + document.left(1).toLower() + document.mid(1),
                                  DevisUi::corpsMailDocument(type, c), pdf, QFileInfo(pdf).fileName(), DevisUi::iconesMail(),
                                  [this, document, client, mail, idCommande, automatique, notifier](bool ok, const QString &erreur) {
        if (!ok) {
            notifier(document + " non envoyé", QString("%1 (%2) : %3").arg(client, mail, erreur), "alerte");
            if (!automatique)
                Dialogue::message(this, "E-mail non envoyé", QString("%1 n'a pas pu être envoyé à %2 :<br>%3")
                                                                  .arg(document, mail, erreur.toHtmlEscaped()), "alerte");
            return;
        }
        Commande::journaliser(idCommande, "Livraison", QString("%1 envoyé par e-mail (%2)%3")
                                                           .arg(document, mail, automatique ? QString(", automatiquement") : QString()));
        notifier(document + " envoyé", QString("%1 l'a reçu par e-mail (%2)%3")
                                           .arg(client, mail, automatique ? QString(" · envoi automatique") : QString()), "commande");
    });
}

//  LIEN POUR LE TÉLÉPHONE : le QR code et les boutons des e-mails ouvrent une page servie par CE PC.
//   - téléphone en 4G / autre Wi-Fi : il faut l'adresse internet (cloudflared, tunnel gratuit de Cloudflare)
//   - téléphone sur le même Wi-Fi : le pare-feu Windows doit laisser entrer le port du serveur
void MainWindow::configurerLienTelephone()
{
    QDialog f(this);
    QFrame *page = preparerDialogue(f, "Lien pour le téléphone du client", 820, 620, this);
    auto *carte = creerCarte("État des liens");
    auto *etat = new QLabel;
    etat->setObjectName("texte");
    etat->setTextFormat(Qt::RichText);
    etat->setWordWrap(true);
    etat->setTextInteractionFlags(Qt::TextSelectableByMouse);
    corpsCarte(carte)->addWidget(etat);
    auto *aide = new QLabel(
        "Le QR code du devis et les boutons des e-mails (Confirmer, Suivre ma commande) ouvrent une page servie par ce PC.<br>"
        "<b>Téléphone en 4G ou sur un autre Wi-Fi</b> : il faut l'<b>adresse Internet</b> (tunnel gratuit de Cloudflare, "
        "cloudflared.exe à côté de l'application). Elle change à chaque démarrage de l'application : renvoyez les devis "
        "envoyés avant. Pour une adresse fixe, écrivez-la dans <b>suivi_url.txt</b>.<br>"
        "<b>Téléphone sur le Wi-Fi de la boutique</b> : le pare-feu Windows doit laisser entrer le port du serveur "
        "(certains Wi-Fi publics ou d'école bloquent quand même les échanges entre appareils : utilisez alors l'adresse Internet).");
    aide->setObjectName("infoImpression");
    aide->setTextFormat(Qt::RichText);
    aide->setWordWrap(true);
    corpsCarte(carte)->addWidget(aide);
    auto *progression = new QLabel;
    progression->setObjectName("infoCarte");
    corpsCarte(carte)->addWidget(progression);

    auto *contenu = new QWidget;
    auto *pile = new QVBoxLayout(contenu);
    pile->setContentsMargins(28, 20, 24, 20);
    pile->addWidget(carte);
    pile->addStretch();
    auto *btnFermer = creerBouton("Fermer", "annulerBas");
    auto *btnPareFeu = creerBouton("Autoriser le pare-feu", "annulerBas");
    auto *btnTester = creerBouton("Ouvrir le lien", "annulerBas");
    auto *btnInternet = creerBouton("Activer l'adresse Internet", "enregistrerBas");
    auto *valeur = new QLabel;
    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(creerEntete("Lien pour le téléphone", "QR code et boutons des e-mails sur le téléphone du client", QString()));
    principal->addWidget(creerDefilement(contenu), 1);
    principal->addWidget(creerBarreBas("LIEN ACTUEL", valeur, {btnFermer, btnPareFeu, btnTester, btnInternet}));
    connect(btnFermer, &QPushButton::clicked, &f, &QDialog::accept);

    auto pareFeu = std::make_shared<bool>(ServeurSuivi::pareFeuAutorise());
    auto maj = [=]() {
        ServeurSuivi &s = ServeurSuivi::instance();
        const QString local = s.actif() ? QString("http://%1:%2").arg(s.adresse()).arg(s.port()) : QString();
        QString t = QString("<b>Serveur de suivi</b> : %1<br>")
                        .arg(s.actif() ? QString("<span style='color:#13878A;'>actif</span> · %1 (Wi-Fi de la boutique)").arg(local)
                                       : QString("<span style='color:#B4432F;'>arrêté</span> (pas de réseau Wi-Fi / Ethernet)"));
        t += QString("<b>Adresse Internet</b> : %1<br>")
                 .arg(s.estPublic() ? QString("<span style='color:#13878A;'>active</span> · %1").arg(s.urlPublique())
                      : s.tunnelEnDemarrage() ? QString("<span style='color:#C2861E;'>démarrage en cours…</span>")
                      : ServeurSuivi::cheminTunnel().isEmpty() ? QString("<span style='color:#B4432F;'>inactive</span> · "
                                                                         "cloudflared.exe absent")
                                                               : QString("<span style='color:#B4432F;'>inactive</span>"));
        t += QString("<b>Pare-feu Windows</b> : %1").arg(*pareFeu ? QString("<span style='color:#13878A;'>autorisé</span>")
                                                                  : QString("<span style='color:#B4432F;'>pas de règle</span> "
                                                                            "(les téléphones du Wi-Fi peuvent être bloqués)"));
        etat->setText(t);
        valeur->setText(s.estPublic() ? QString("Internet") : s.actif() ? QString("Wi-Fi seulement") : QString("aucun"));
        btnInternet->setEnabled(s.actif() && !s.estPublic() && !s.tunnelEnDemarrage());
        btnPareFeu->setEnabled(!*pareFeu);
    };
    auto *minuteur = new QTimer(&f);
    connect(minuteur, &QTimer::timeout, &f, maj);
    minuteur->start(1000);
    maj();

    connect(btnPareFeu, &QPushButton::clicked, &f, [=]() {
        ServeurSuivi::autoriserPareFeu();      // Windows demande la confirmation (administrateur)
        progression->setText("Confirmez dans la fenêtre de Windows (droits d'administrateur)...");
        QTimer::singleShot(6000, progression, [=] {
            *pareFeu = ServeurSuivi::pareFeuAutorise();
            progression->setText(*pareFeu ? QString("Pare-feu : règle ajoutée.") : QString("Pare-feu : la règle n'a pas été ajoutée."));
        });
    });
    connect(btnTester, &QPushButton::clicked, &f, [] {
        const ServeurSuivi &s = ServeurSuivi::instance();
        const QString url = s.estPublic() ? s.urlPublique() + "/s/test" : QString("http://%1:%2/s/test").arg(s.adresse()).arg(s.port());
        QDesktopServices::openUrl(QUrl(url));  // page « lien invalide » : le serveur répond, le lien marche
    });
    connect(btnInternet, &QPushButton::clicked, &f, [=, &f]() {
        if (!ServeurSuivi::cheminTunnel().isEmpty()) {
            ServeurSuivi::instance().activerTunnel();
            progression->setText("Démarrage du tunnel : l'adresse arrive dans quelques secondes...");
            return;
        }
#ifdef Q_OS_WIN
        if (!Dialogue::confirmer(&f, "Adresse Internet",
                                  "Télécharger <b>cloudflared.exe</b> (programme officiel de Cloudflare, environ 60 Mo, depuis "
                                  "github.com/cloudflare/cloudflared) à côté de l'application, puis le lancer ?",
                                  "Télécharger"))
            return;
        auto *reseau = new QNetworkAccessManager(&f);
        QNetworkRequest req(QUrl("https://github.com/cloudflare/cloudflared/releases/latest/download/cloudflared-windows-amd64.exe"));
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reponse = reseau->get(req);
        btnInternet->setEnabled(false);
        connect(reponse, &QNetworkReply::downloadProgress, progression, [progression](qint64 recu, qint64 total) {
            progression->setText(total > 0 ? QString("Téléchargement de cloudflared.exe : %1 %").arg(recu * 100 / total)
                                           : QString("Téléchargement de cloudflared.exe : %1 Mo").arg(recu / 1048576));
        });
        connect(reponse, &QNetworkReply::finished, progression, [reponse, progression]() {
            reponse->deleteLater();
            if (reponse->error() != QNetworkReply::NoError) {
                progression->setText("Téléchargement impossible : " + reponse->errorString());
                return;
            }
            const QString chemin = QCoreApplication::applicationDirPath() + "/cloudflared.exe";
            QFile fichier(chemin + ".part");
            if (!fichier.open(QIODevice::WriteOnly) || fichier.write(reponse->readAll()) <= 0) {
                progression->setText("Impossible d'écrire " + QDir::toNativeSeparators(chemin));
                return;
            }
            fichier.close();
            QFile::remove(chemin);
            QFile::rename(chemin + ".part", chemin);
            progression->setText("cloudflared.exe installé : démarrage du tunnel...");
            ServeurSuivi::instance().activerTunnel();
        });
#else
        progression->setText("Placez cloudflared à côté de l'application, puis réessayez.");
#endif
    });
    styleFusion(page);
    f.exec();
}

//  OUTILS PARTAGÉS (module Fournisseurs : achats présentés comme les ventes)
namespace DevisUi {
void enTeteDocument(QPainter &p, const QString &titre, const QString &ligne2, const QString &ligne3) { enTete(p, titre, ligne2, ligne3); }
void cadreDocument(QPainter &p, const QRectF &r, const QString &titre, const QStringList &lignes, bool premiereEnGras)
{
    cadreTexte(p, r, titre, lignes, premiereEnGras);
}
void piedDocument(QPainter &p, const QString &texte, int page, int pages) { piedDePage(p, texte, page, pages); }
// une étape de la vente : fait / courant (à faire maintenant) / attente / alerte (Fabriquer) / encours / refus
QPushButton *etapeVente(const QString &texte, const QString &style, const QString &icone, const QString &aide)
{
    struct S { const char *fond, *texte, *bord, *icone; };
    static const QHash<QString, S> styles = {
        {"fait", {"#E2EEE4", "#13878A", "#C4ECE2", "#13878A"}},    {"courant", {"#FBEADB", "#B9561A", "#E2712B", "#B9561A"}},   // à faire maintenant
        {"attente", {"#FFFDF8", "#4B6461", "#DCD2C1", "#5AA29B"}}, {"alerte", {"#E2712B", "#FFFDF8", "#E2712B", "#FFFDF8"}},
        {"encours", {"#F6EACB", "#8A5D0F", "#C2861E", "#8A5D0F"}}, {"refus", {"#F6E1DA", "#B4432F", "#F6E1DA", "#B4432F"}},
        {"option", {"#FFFDF8", "#13878A", "#DCD2C1", "#13878A"}}};                // utile, mais pas obligatoire
    const S s = styles.value(style, styles.value("attente"));
    auto *b = new QPushButton(texte);
    b->setIcon(DevisUi::iconeQt(style == "fait" ? QString("ok") : icone, s.icone));
    b->setIconSize(QSize(13, 13));
    b->setFixedHeight(26);
    b->setToolTip(aide);
    b->setEnabled(style != "attente");
    b->setCursor(style == "attente" ? Qt::ArrowCursor : Qt::PointingHandCursor);
    b->setStyleSheet(QString("QPushButton{background:%1;color:%2;border:1px %5 %3;border-radius:13px;padding:0 10px;"
                             "font-size:11px;font-weight:bold;}QPushButton:hover{border:1px solid %4;}")
                         .arg(s.fond, s.texte, s.bord, s.icone, style == "attente" ? "dashed" : "solid"));
    return b;
}
QString gabaritMail(const char *cidIcone, const QString &titre, const QString &corps) { return gabarit(cidIcone, titre, corps); }
QString boutonMail(const QString &lien, const QString &texte, const char *cid, bool plein, const QString &couleur)
{
    return bouton(lien, texte, cid, plein, couleur);
}
QString montant(double v) { return dt3(v); }
bool emailValide(const QString &email) { return mailValide(email); }
} // namespace DevisUi

//  FACTURE D'AVOIR (A4) : en-tête, émetteur / client, paquets rendus, HT / TVA / TTC,
//  somme en lettres, remboursement, cachet. Données préparées par MainWindow::etablirAvoir.
void AvoirImprimable::dessinerPage(QPainter &p, int) const
{
    using namespace dessin;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.fillRect(QRect(0, 0, LARGEUR, HAUTEUR), Qt::white);
    const qreal marge = 60, largeur = LARGEUR - 2 * marge;
    const QColor ORANGE("#E2712B");

    enTete(p, "Facture d'avoir", "Dar el san3aa  ·  annule tout ou partie d'une facture",
           QString("N° %1   ·   le %2   ·   facture %3%4   ·   commande %5")
               .arg(numero, date.toString("dd/MM/yyyy"), numFacture,
                    dateFacture.isValid() ? " du " + dateFacture.toString("dd/MM/yyyy") : QString(), idCommande));

    qreal y = 256;
    const qreal lc = (largeur - 30) / 2;
    cadreTexte(p, QRectF(marge, y, lc, 176), "Émetteur",
               {Entreprise::RAISON_SOCIALE, Entreprise::ADRESSE,
                "MF : " + Entreprise::MATRICULE + "  ·  RNE : " + Entreprise::RNE}, true);
    QStringList ligne2;
    if (!telephone.isEmpty()) ligne2 << "Tél. " + telephone;
    if (!adresse.isEmpty()) ligne2 << adresse;
    cadreTexte(p, QRectF(marge + lc + 30, y, lc, 176), "Client",
               {client, ligne2.isEmpty() ? QString("—") : ligne2.join("  ·  "),
                mfClient.isEmpty() ? QString("MF : — (client particulier)") : "MF : " + mfClient}, true);
    y += 176 + 26;

    // motif (bandeau orange clair)
    {
        QPainterPath b;
        b.addRoundedRect(QRectF(marge, y, largeur, 64), 12, 12);
        p.fillPath(b, QColor("#FBEBDD"));
        p.setPen(ORANGE);
        p.setFont(police(16, true));
        Langue::drawText(p, QRectF(marge + 20, y, 120, 64), Qt::AlignLeft | Qt::AlignVCenter, "MOTIF");
        p.setPen(TEXTE);
        p.setFont(police(18));
        Langue::drawText(p, QRectF(marge + 130, y, largeur - 150, 64), Qt::AlignLeft | Qt::AlignVCenter,
                         couper(p, motif, largeur - 150));
        y += 64 + 26;
    }

    // tableau des paquets rendus (ou une ligne « montant »)
    const qreal lPaquets = 140, lPrix = 220, lMontant = 230, lDesig = largeur - lPaquets - lPrix - lMontant;
    const qreal xPaquets = marge + lDesig, xPrix = xPaquets + lPaquets, xMontant = xPrix + lPrix;
    const qreal hl = 44, hr = 58;
    QPainterPath entete;
    entete.addRoundedRect(QRectF(marge, y, largeur, hl), 10, 10);
    p.fillPath(entete, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(16, true));
    Langue::drawText(p, QRectF(marge + 18, y, lDesig - 18, hl), Qt::AlignLeft | Qt::AlignVCenter, "Désignation");
    Langue::drawText(p, QRectF(xPaquets, y, lPaquets, hl), Qt::AlignCenter, "Paquets rendus");
    Langue::drawText(p, QRectF(xPrix, y, lPrix - 16, hl), Qt::AlignRight | Qt::AlignVCenter, "Prix paquet HT");
    Langue::drawText(p, QRectF(xMontant, y, lMontant - 16, hl), Qt::AlignRight | Qt::AlignVCenter, "Montant HT");
    y += hl;
    auto rangee = [&](int i, const QString &desig, const QString &paquets, const QString &prix, const QString &mt) {
        if (i % 2) p.fillRect(QRectF(marge, y, largeur, hr), FOND);
        p.setPen(TEXTE);
        p.setFont(police(18, true));
        Langue::drawText(p, QRectF(marge + 18, y, lDesig - 24, hr), Qt::AlignLeft | Qt::AlignVCenter, couper(p, desig, lDesig - 24));
        p.setPen(TEAL);
        p.setFont(police(19, true));
        Langue::drawText(p, QRectF(xPaquets, y, lPaquets, hr), Qt::AlignCenter, paquets);
        p.setPen(TEXTE);
        p.setFont(police(17));
        Langue::drawText(p, QRectF(xPrix, y, lPrix - 16, hr), Qt::AlignRight | Qt::AlignVCenter, prix);
        p.setFont(police(17, true));
        Langue::drawText(p, QRectF(xMontant, y, lMontant - 16, hr), Qt::AlignRight | Qt::AlignVCenter, mt);
        y += hr;
    };
    if (lignes.isEmpty())
        rangee(0, motif, "—", "—", dt(ht));
    for (int i = 0; i < lignes.size() && y < 1100; ++i)
        rangee(i, lignes[i].produit, QString::number(lignes[i].paquets), dt(lignes[i].prixHt), dt(lignes[i].prixHt * lignes[i].paquets));
    p.setPen(QPen(BORD, 2));
    p.drawLine(QPointF(marge, y), QPointF(marge + largeur, y));
    y += 30;

    // totaux (à droite) et cachet (à gauche)
    const qreal lr = 470, xr = LARGEUR - marge - lr;
    qreal yr = y;
    auto ligne = [&](const QString &etiquette, const QString &valeur) {
        p.setPen(GRIS);
        p.setFont(police(19));
        Langue::drawText(p, QRectF(xr, yr, 260, 34), Qt::AlignLeft | Qt::AlignVCenter, etiquette);
        p.setPen(TEXTE);
        p.setFont(police(20, true));
        Langue::drawText(p, QRectF(xr + 200, yr, lr - 200, 34), Qt::AlignRight | Qt::AlignVCenter, valeur);
        yr += 38;
    };
    const double tva = ht * Produit::TAUX_TVA, ttc = ht + tva;
    ligne("Facture d'origine HT", dt(totalFactureHt));
    ligne("Total de l'avoir HT", dt(ht));
    ligne(QString("TVA %1 %").arg(qRound(Produit::TAUX_TVA * 100)), dt(tva));
    yr += 6;
    QPainterPath total;
    total.addRoundedRect(QRectF(xr, yr, lr, 74), 14, 14);
    p.fillPath(total, TEAL);
    p.setPen(Qt::white);
    p.setFont(police(19, true));
    Langue::drawText(p, QRectF(xr + 20, yr, 220, 74), Qt::AlignLeft | Qt::AlignVCenter, "Net de l'avoir TTC");
    p.setFont(police(30, true));
    Langue::drawText(p, QRectF(xr + 200, yr, lr - 220, 74), Qt::AlignRight | Qt::AlignVCenter, dt(ttc));
    yr += 90;
    DevisUi::dessinerCachet(p, QPointF(marge + 130, y + 120), 110, "AVOIR", QDateTime::currentDateTime());

    // remboursement + somme en lettres
    qreal yb = qMax(yr, y + 260) + 10;
    {
        QPainterPath b;
        b.addRoundedRect(QRectF(marge, yb, largeur, 96), 12, 12);
        p.fillPath(b, QColor("#E4EFEA"));
        p.setPen(TEAL);
        p.setFont(police(16, true));
        Langue::drawText(p, QRectF(marge + 20, yb + 10, largeur - 40, 30), Qt::AlignLeft | Qt::AlignVCenter, "REMBOURSEMENT");
        p.setPen(TEXTE);
        p.setFont(police(20, true));
        Langue::drawText(p, QRectF(marge + 20, yb + 42, largeur - 40, 40), Qt::AlignLeft | Qt::AlignVCenter,
                         couper(p, remboursement + (remisEnStock ? QString("   ·   paquets rendus remis en stock") : QString()),
                                largeur - 40));
        yb += 96 + 24;
    }
    p.setPen(TEXTE);
    p.setFont(police(17, true));
    Langue::drawText(p, QRectF(marge, yb, largeur, 30), Qt::AlignLeft | Qt::AlignVCenter,
                     couper(p, "Arrêté le présent avoir à la somme de : " + montantEnLettres(ttc) + " TTC.", largeur));
    p.setPen(GRIS);
    p.setFont(police(15));
    Langue::drawText(p, QRectF(marge, yb + 34, largeur, 28), Qt::AlignLeft | Qt::AlignVCenter,
                     couper(p, QString("Cet avoir annule %1 la facture %2. Le timbre fiscal de la facture n'est pas remboursable.")
                                   .arg(qAbs(ht - totalFactureHt) < 0.001 ? "totalement" : "partiellement", numFacture), largeur));
    piedDePage(p, couper(p, QString("Avoir %1 · %2").arg(numero, Entreprise::mentionsLegales()), largeur - 200), 0, 1);
    p.restore();
}
#endif // AVEC_COMMANDE

//  Entrée en stock (Arduino) : partie GRAPHIQUE
//    - bouton « Balance » sur la page Produits et dans les Actions rapides des Commandes
//    - fenêtre : connexion à l'Arduino, étiquette -> produit (ROUGE, BLEU, VERT, JAUNE),
//      poids d'une pièce, pièces du paquet en cours, journal des dépôts, essai sans Arduino
//    - après chaque dépôt : pages Produits / Commandes relues, notification (cloche)
//      quand un paquet est complet, avec les commandes en préparation qui attendent ce produit
//  La partie métier (QSerialPort + SQL) est dans produit.h / produit.cpp (classe EntreeStock).

// Couleur affichée pour chaque étiquette
static QString codeEtiquette(const QString &couleur)
{
    if (couleur == "ROUGE") return "#D64545";
    if (couleur == "BLEU") return "#2F6FD6";
    if (couleur == "VERT") return "#2E9E5B";
    if (couleur == "JAUNE") return "#D4A017";
    return "#9AA5A6";
}

// Texte du bouton : « ⚖ Balance » + point vert / gris selon la connexion
static void majBoutonBalance(QPushButton *b, bool connecte)
{
    if (!b) return;
    b->setText("  Balance");
    b->setIcon(FenetreArduino::pastilleEtat(connecte));
    b->setIconSize(QSize(20, 20));
    b->setToolTip(connecte ? "Balance Arduino connectée : étiquettes, poids, journal des dépôts"
                           : "Balance Arduino non connectée : cliquer pour la connecter");
}

void MainWindow::integrerBalanceArduino()
{
    QString erreur;
    if (!EntreeStock::preparerBase(&erreur))
        qWarning("Entree en stock : %s", qPrintable(erreur));

    m_balance = new EntreeStock(this);

    // ---- page Produits : bouton à gauche de « Imprimer » (placé par placerElementsProduits) ----
    m_btnBalanceProd = new QPushButton(ui->pageProduits);
    m_btnBalanceProd->setCursor(Qt::PointingHandCursor);
    m_btnBalanceProd->setStyleSheet(FenetreArduino::STYLE_BOUTON_ARDUINO);
    m_btnBalanceProd->resize(124, 38);
    m_btnBalanceProd->show();
    connect(m_btnBalanceProd, &QPushButton::clicked, this, &MainWindow::ouvrirBalanceArduino);

    majBoutonBalance(m_btnBalanceProd, false);
    connect(m_balance, &EntreeStock::etatChange, this, [this](bool connecte, const QString &) {
        majBoutonBalance(m_btnBalanceProd, connecte);
    });
    connect(m_balance, &EntreeStock::depotTraite, this, &MainWindow::apresDepotArduino);

    placerElementsProduits();
#ifdef AVEC_COMMANDE
    placerElementsCommandes();
#endif

    // connexion automatique (silencieuse) un peu après l'ouverture de la fenêtre
    QTimer::singleShot(1500, this, [this]() { m_balance->connecter(); });
}

// Après chaque dépôt : les pages sont relues ; paquet complet -> notification + commandes qui l'attendent
void MainWindow::apresDepotArduino(const EntreeStock::Depot &d)
{
    if (d.ok && moduleActif(ui->pageProduits) && !m_pageForm)
        afficherProduits();
#ifdef AVEC_COMMANDE
    if (d.paquetComplet && moduleActif(ui->pageCommandes))
        afficherCommandes();

    if (!d.paquetComplet || !m_centreNotifs)
        return;

    // Module Commandes : commandes en préparation qui contiennent ce produit
    QStringList enAttente;
    QSqlQuery q;
    q.prepare("SELECT DISTINCT m.ID FROM COMMANDE m JOIN CONTENIR c ON c.ID_COMMANDE = m.ID "
              "WHERE c.ID_PRODUIT = ? AND m.STATUT = 'Préparation' ORDER BY m.ID");
    q.addBindValue(d.idProduit);
    if (q.exec())
        while (q.next())
            enAttente << q.value(0).toString();

    NotificationApp n;
    n.cle = QString("entree-stock-%1-%2").arg(d.idProduit).arg(d.date.toMSecsSinceEpoch());
    n.categorie = "stock";
    n.titre = "Paquet ajouté au stock : " + d.nomProduit;
    n.message = QString("Étiquette %1 · %2 pièce(s) pesée(s) · stock : %3 paquet(s)")
                    .arg(d.couleur).arg(d.piecesParPaquet).arg(d.stockPaquets);
    if (!enAttente.isEmpty())
        n.message += QString(" · en préparation : %1").arg(enAttente.join(", "));
    n.module = enAttente.isEmpty() ? "produits" : "commandes";
    n.cible = enAttente.isEmpty() ? QString::number(d.idProduit) : enAttente.first();
    n.date = d.date;
    m_centreNotifs->ajouter(n);
#endif
}

//  Fenêtre « Balance Arduino »
void MainWindow::ouvrirBalanceArduino()
{
    QDialog fenetre(this);
    fenetre.setWindowTitle("Entrée en stock : balance Arduino");
    const FenetreArduino::Cadre cadre = FenetreArduino::construire(
        fenetre, "balance", "Entrée en stock", "Balance + capteur de couleur (Arduino)",
        "Posez l'article dans la boîte, étiquette face au capteur : couleur et poids sont lus ensemble.\n\n"
        "Bonne étiquette + bon poids : la pièce est comptée. Paquet complet : +1 paquet en stock.",
        QSize(1220, 740));
    auto *racine = cadre.contenu;
    auto *etat = cadre.etat;
    auto *comboPort = cadre.port;
    auto *btnConnecter = cadre.connecter;
    racine->addWidget(FenetreArduino::entete("Étiquettes de couleur",
                                             "Chaque couleur correspond à un produit et au poids d'une pièce"));

    auto majConnexion = [=]() {
        const bool c = m_balance->estConnecte();
        etat->setText(c ? QString("<b style='color:#9BE7B5'>●</b> Arduino connecté sur <b>%1</b>").arg(m_balance->port())
                        : QString("<b style='color:#FFB38A'>●</b> Non connecté %1")
                              .arg(m_balance->derniereErreur().isEmpty() ? "" : "· " + m_balance->derniereErreur()));
        btnConnecter->setText(c ? "Déconnecter" : "Connecter");
        comboPort->setEnabled(!c);
        if (!c) {
            const QString avant = comboPort->currentText();
            comboPort->clear();
            comboPort->addItem("Détection automatique");
            comboPort->addItems(EntreeStock::portsDisponibles());
            const int i = comboPort->findText(avant);
            if (i >= 0) comboPort->setCurrentIndex(i);
        }
    };
    connect(btnConnecter, &QPushButton::clicked, &fenetre, [=]() {
        if (m_balance->estConnecte())
            m_balance->deconnecter();
        else
            m_balance->connecter(comboPort->currentIndex() > 0 ? comboPort->currentText() : QString());
        majConnexion();
    });
    connect(m_balance, &EntreeStock::etatChange, &fenetre, [=](bool, const QString &) { majConnexion(); });
    majConnexion();

    // ---------- Étiquettes : couleur -> produit + poids d'une pièce ----------
    auto *carteEtiquettes = new QFrame;
    carteEtiquettes->setObjectName("carte");
    auto *grille = new QGridLayout(carteEtiquettes);
    grille->setContentsMargins(20, 16, 20, 16);
    grille->setHorizontalSpacing(16);
    grille->setVerticalSpacing(10);
    const QStringList entetes = {"Étiquette", "Produit lié", "Poids d'une pièce", "Paquet en cours", "Stock", "Capteur"};
    for (int c = 0; c < entetes.size(); ++c) {
        auto *l = new QLabel(entetes[c].toUpper());
        l->setObjectName("enteteGrille");
        grille->addWidget(l, 0, c);
    }

    const QList<Produit> produits = Produit::lister();
    QList<QComboBox *> combos;
    QList<QDoubleSpinBox *> poids;
    QList<QLabel *> enCours, stocks;
    QMap<QString, QPushButton *> boutonsReglage;     // ROUGE, BLEU..., BOITE, POIDS
    for (int i = 0; i < EntreeStock::COULEURS.size(); ++i) {
        const QString couleur = EntreeStock::COULEURS[i];
        auto *pastille = new QLabel(couleur);
        pastille->setAlignment(Qt::AlignCenter);
        pastille->setFixedSize(84, 26);
        pastille->setStyleSheet(QString("background:%1;color:white;border-radius:13px;font-weight:bold;")
                                    .arg(codeEtiquette(couleur)));
        auto *combo = new QComboBox;
        combo->addItem("— aucun produit —", 0);
        for (const Produit &p : produits)
            combo->addItem(QString("PRD-%1 · %2").arg(p.id(), 4, 10, QChar('0')).arg(p.nom()), p.id());
        combo->setMinimumWidth(220);
        auto *spin = new QDoubleSpinBox;
        spin->setRange(10, 20000);
        spin->setDecimals(0);
        spin->setSuffix(" g");
        spin->setValue(EntreeStock::poidsParDefaut(couleur));   // ROUGE 500 g, BLEU 250 g...
        auto *lEnCours = new QLabel("—");
        auto *lStock = new QLabel("—");
        grille->addWidget(pastille, i + 1, 0);
        grille->addWidget(combo, i + 1, 1);
        grille->addWidget(spin, i + 1, 2);
        grille->addWidget(lEnCours, i + 1, 3);
        grille->addWidget(lStock, i + 1, 4);
        auto *btnCapturer = new QPushButton("Capturer");
        btnCapturer->setToolTip("Cliquez, puis posez l'article dans la boîte comme d'habitude : sa couleur est enregistrée");
        grille->addWidget(btnCapturer, i + 1, 5);
        boutonsReglage[couleur] = btnCapturer;
        combos << combo; poids << spin; enCours << lEnCours; stocks << lStock;
    }
    racine->addWidget(carteEtiquettes);

    // ---------- Réglage : boîte à ignorer, calibration du poids ----------
    auto *ligneReglage = new QHBoxLayout;
    ligneReglage->setSpacing(8);
    auto *btnBoite = new QPushButton("Capturer la boîte");
    btnBoite->setToolTip("Boîte vide : sa lumière sert de référence (fait aussi par « Zéro »)");
    auto *spinConnu = new QDoubleSpinBox;
    spinConnu->setDecimals(0);
    spinConnu->setRange(20, 5000);
    spinConnu->setSuffix(" g");
    spinConnu->setValue(500);
    spinConnu->setFixedWidth(124);
    auto *btnCalibrer = new QPushButton("Calibrer le poids");
    btnCalibrer->setToolTip("Corrige la balance avec un objet dont vous connaissez le poids");
    auto *noteReglage = new QLabel("Boîte vide : « Zéro ». Puis capturez chaque étiquette.");
    noteReglage->setWordWrap(true);
    auto *btnPeser = new QPushButton("Peser un objet");
    btnPeser->setCheckable(true);
    btnPeser->setToolTip("Affiche le poids en direct ; rien n'est ajouté au stock");
    ligneReglage->addWidget(btnPeser);
    auto *btnZero = new QPushButton("Zéro");
    btnZero->setToolTip("Boîte vide : remet le poids à 0 g");
    ligneReglage->addWidget(btnZero);
    boutonsReglage["ZERO"] = btnZero;
    ligneReglage->addWidget(btnBoite);
    ligneReglage->addWidget(new QLabel("Poids connu :"));
    ligneReglage->addWidget(spinConnu);
    ligneReglage->addWidget(btnCalibrer);
    ligneReglage->addWidget(noteReglage, 1);
    racine->addLayout(ligneReglage);
    boutonsReglage["BOITE"] = btnBoite;
    boutonsReglage["POIDS"] = btnCalibrer;

    auto *attente = new QTimer(&fenetre);            // l'Arduino ne répond pas : on libère les boutons
    attente->setSingleShot(true);
    auto noter = [=](const QString &texte, const QString &couleur) {
        noteReglage->setText(texte);
        noteReglage->setStyleSheet(couleur.isEmpty() ? QString() : "color:" + couleur + ";font-weight:bold;");
    };
    auto activerReglages = [=](bool actifs) {
        for (QPushButton *b : boutonsReglage) b->setEnabled(actifs);
    };
    auto marquerFait = [=](const QString &quoi) {
        if (QPushButton *b = boutonsReglage.value(quoi))
            b->setText(quoi == "BOITE" ? "Boîte capturée ✓" : quoi == "POIDS" ? "Poids calibré ✓" : "Capturée ✓");
    };
    auto lancer = [=](const QString &texte, int delai) {
        activerReglages(false);
        noter(texte, "#13878A");
        attente->start(delai);
    };
    connect(attente, &QTimer::timeout, &fenetre, [=]() {
        activerReglages(m_balance->estConnecte());
        noter("L'Arduino ne répond pas : cliquez « Déconnecter » puis « Connecter ».", "#C0392B");
    });
    for (auto it = boutonsReglage.constBegin(); it != boutonsReglage.constEnd(); ++it) {
        const QString quoi = it.key();
        if (quoi == "POIDS" || quoi == "ZERO") continue;
        connect(it.value(), &QPushButton::clicked, &fenetre, [=]() {
            lancer(quoi == "BOITE" ? QString("Laissez la boîte vide…")
                                   : QString("Posez l'article à étiquette %1 dans la boîte, comme d'habitude…").arg(quoi), 16000);
            m_balance->capturer(quoi);
        });
    }
    connect(btnZero, &QPushButton::clicked, &fenetre, [=]() {
        m_balance->remettreZero();
        noter("Balance remise à zéro (la boîte doit être vide).", "#3F7A58");
    });
    // ---------- Pesée en direct ----------
    connect(btnPeser, &QPushButton::toggled, &fenetre, [=](bool active) {
        m_balance->peser(active);
        btnPeser->setText(active ? "Arrêter la pesée" : "Peser un objet");
        activerReglages(!active && m_balance->estConnecte());
        btnZero->setEnabled(m_balance->estConnecte());      // utile aussi pendant la pesée
        if (active) { noter("Posez l'objet sur la balance…", "#13878A"); attente->start(6000); }
        else attente->stop();
    });
    connect(m_balance, &EntreeStock::peseeRecue, &fenetre, [=](const QString &valeur) {
        attente->stop();
        if (valeur == "FIN") { btnPeser->setChecked(false); return; }
        if (!btnPeser->isChecked()) return;
        noter(valeur == "MUETTE" ? QString("Balance muette : vérifiez les fils du HX711")
                                 : QString("<span style='font-size:22px'>%1 g</span>").arg(valeur == "-0" ? "0" : valeur),
              valeur == "MUETTE" ? "#C0392B" : "#13878A");
    });
    connect(&fenetre, &QDialog::finished, m_balance, [this, btnPeser]() {
        if (btnPeser->isChecked()) m_balance->peser(false);
    });
    connect(btnCalibrer, &QPushButton::clicked, &fenetre, [=, &fenetre]() {
        if (QMessageBox::question(&fenetre, "Calibrer le poids",
                                  QString("Videz la balance, puis cliquez OK.\nL'objet de %1 g se pose ensuite.")
                                      .arg(qRound(spinConnu->value())),
                                  QMessageBox::Ok | QMessageBox::Cancel) != QMessageBox::Ok)
            return;
        lancer("Mise à zéro, ne posez rien…", 38000);
        m_balance->calibrer(qRound(spinConnu->value()));
    });
    connect(m_balance, &EntreeStock::poserObjet, &fenetre, [=](int g) {
        noter(QString("Posez maintenant l'objet de %1 g et n'y touchez plus…").arg(g), "#13878A");
    });
    connect(m_balance, &EntreeStock::reglageTermine, &fenetre, [=](const QString &quoi, bool ok, const QString &detail) {
        attente->stop();
        activerReglages(true);
        if (ok) marquerFait(quoi);
        const QString nom = quoi == "POIDS" ? "Poids" : quoi == "BOITE" ? "Boîte" : "Étiquette " + quoi;
        noter(ok ? nom + (quoi == "POIDS" ? " calibré ✓" : quoi == "BOITE" ? " vide enregistrée ✓"
                                                                               : " enregistrée ✓")
                 : nom + " : " + detail, ok ? "#3F7A58" : "#C0392B");
    });
    connect(m_balance, &EntreeStock::reglagesRecus, &fenetre, [=](const QStringList &faits) {
        for (const QString &f : faits) marquerFait(f);
    });
    connect(m_balance, &EntreeStock::etatChange, &fenetre, [=](bool connecte, const QString &) {
        attente->stop();
        btnPeser->setChecked(false);
        btnPeser->setEnabled(connecte);
        activerReglages(connecte);
        if (connecte)      // l'Arduino redémarre quand le port s'ouvre
            QTimer::singleShot(6000, m_balance, [this]() { m_balance->demanderReglages(); });
    });
    activerReglages(m_balance->estConnecte());
    btnPeser->setEnabled(m_balance->estConnecte());
    m_balance->demanderReglages();

    // relit les étiquettes dans la base (après un enregistrement ou un dépôt)
    auto relire = [=](bool aussiChoix) {
        const QList<EntreeStock::Etiquette> liste = EntreeStock::etiquettes();
        for (int i = 0; i < liste.size(); ++i) {
            const EntreeStock::Etiquette &e = liste[i];
            if (aussiChoix) {
                const int idx = combos[i]->findData(e.idProduit);
                combos[i]->setCurrentIndex(idx >= 0 ? idx : 0);
                poids[i]->setValue(e.poidsPiece);
            }
            enCours[i]->setText(e.idProduit ? QString("%1 / %2 pièce(s)").arg(e.piecesRecues).arg(e.piecesParPaquet)
                                            : "—");
            stocks[i]->setText(e.idProduit ? QString("%1 paquet(s)").arg(e.stockPaquets) : "—");
        }
    };
    relire(true);

    // ---------- Journal + essai sans Arduino ----------
    auto *journal = new QListWidget;
    journal->setMinimumHeight(120);
    auto ajouterAuJournal = [=](const EntreeStock::Depot &d) {
        const QString icone = !d.ok ? "✕" : (d.paquetComplet ? "■" : "✓");
        auto *item = new QListWidgetItem(QString("%1  %2   %3").arg(d.date.toString("HH:mm:ss"), icone, d.message));
        item->setForeground(QColor(!d.ok ? "#C0392B" : (d.paquetComplet ? "#13878A" : "#3F7A58")));
        journal->insertItem(0, item);
    };
    for (int i = m_balance->journal().size() - 1; i >= 0; --i)
        ajouterAuJournal(m_balance->journal()[i]);
    connect(m_balance, &EntreeStock::depotTraite, &fenetre, [=](const EntreeStock::Depot &d) {
        ajouterAuJournal(d);
        relire(false);
    });
    // Ce que dit l'Arduino (en gris) : étiquette vue, zéro fait, balance muette...
    connect(m_balance, &EntreeStock::ligneRecue, &fenetre, [=](const QString &ligne) {
        if (ligne.startsWith("ART:") || ligne.startsWith(">>>"))
            return;                                   // déjà affiché comme dépôt
        if (!(ligne.startsWith("Etiquette vue") || ligne.startsWith("Lu en") || ligne.startsWith("[ERR]") || ligne.startsWith("Tare")
              || ligne.startsWith("Balance") || ligne.startsWith("Panier") || ligne.startsWith("Pret")
              || ligne.startsWith("=====")))
            return;
        auto *item = new QListWidgetItem(QString("%1  ·  Arduino : %2")
                                             .arg(QTime::currentTime().toString("HH:mm:ss"), ligne));
        item->setForeground(QColor(ligne.startsWith("[ERR]") ? "#C0392B" : "#8C918A"));
        journal->insertItem(0, item);
        while (journal->count() > 200)
            delete journal->takeItem(journal->count() - 1);
    });
    racine->addWidget(FenetreArduino::section("Derniers dépôts"));
    racine->addWidget(journal, 1);

    auto *ligneEssai = new QHBoxLayout;
    ligneEssai->setSpacing(8);
    auto *comboEssai = new QComboBox;
    comboEssai->addItems(EntreeStock::COULEURS);
    comboEssai->addItem("INCONNUE");
    comboEssai->setFixedWidth(130);
    auto *spinEssai = new QDoubleSpinBox;
    spinEssai->setRange(0, 20000);
    spinEssai->setDecimals(0);
    spinEssai->setSuffix(" g");
    spinEssai->setFixedWidth(124);
    spinEssai->setValue(EntreeStock::poidsParDefaut(comboEssai->currentText()));
    connect(comboEssai, &QComboBox::currentTextChanged, &fenetre, [=](const QString &c) {
        spinEssai->setValue(EntreeStock::poidsParDefaut(c));
    });
    auto *btnEssai = new QPushButton("Simuler un dépôt");
    btnEssai->setToolTip("Essai sans Arduino : fait comme si cette étiquette et ce poids avaient été lus");
    auto *texteEssai = new QLabel("Essai :");
    ligneEssai->addWidget(texteEssai);
    ligneEssai->addWidget(comboEssai);
    ligneEssai->addWidget(spinEssai);
    ligneEssai->addWidget(btnEssai);
    FenetreArduino::cacherEssai(&fenetre, {texteEssai, comboEssai, spinEssai, btnEssai});
    ligneEssai->addStretch();
    connect(btnEssai, &QPushButton::clicked, &fenetre, [=]() {
        m_balance->traiterDepot(comboEssai->currentText(), spinEssai->value());
    });

    // ---------- Boutons ----------
    auto *ligneBas = ligneEssai;   // l'essai à gauche, « Enregistrer » à droite
    racine->addLayout(ligneBas);
    auto *btnEnregistrer = new QPushButton("Enregistrer les étiquettes");
    btnEnregistrer->setObjectName("principal");
    btnEnregistrer->setMinimumWidth(236);
    ligneBas->addStretch();
    ligneBas->addWidget(btnEnregistrer);
    connect(btnEnregistrer, &QPushButton::clicked, &fenetre, [=, &fenetre]() {
        // un produit ne peut avoir qu'une seule étiquette
        QMap<int, QString> dejaPris;
        for (int i = 0; i < combos.size(); ++i) {
            const int id = combos[i]->currentData().toInt();
            if (id == 0) continue;
            if (dejaPris.contains(id)) {
                QMessageBox::warning(&fenetre, "Étiquettes",
                                     QString("Le même produit est lié à %1 et à %2 : une étiquette par produit.")
                                         .arg(dejaPris[id], EntreeStock::COULEURS[i]));
                return;
            }
            dejaPris[id] = EntreeStock::COULEURS[i];
        }
        QString erreur;
        if (!EntreeStock::preparerBase(&erreur)) {
            QMessageBox::warning(&fenetre, "Étiquettes", "Base : " + erreur);
            return;
        }
        for (int i = 0; i < combos.size(); ++i)
            if (!EntreeStock::lier(EntreeStock::COULEURS[i], combos[i]->currentData().toInt(), poids[i]->value(),
                                   &erreur)) {
                QMessageBox::warning(&fenetre, "Étiquettes", "Base : " + erreur);
                return;
            }
        relire(true);
        QMessageBox::information(&fenetre, "Étiquettes", "Étiquettes enregistrées.");
    });

    fenetre.exec();
}

//  MODULE PRODUIT - ESSAYAGE VIRTUEL (partie GRAPHIQUE) : voir essayageinterface.h
//  Aucune requête SQL ici : les articles sont lus par la classe Produit, le calcul est dans Essayage.

using namespace ProduitInterface;

namespace EssayageUi {

namespace {

// Feuille de style de la fenêtre : sobre, couleurs de l'application, aucun effet décoratif
const char *const STYLE_ESSAYAGE = R"(
QFrame#barreActions { background:white; border:none; border-bottom:1px solid #DCEBED; }
QLabel#etape { color:#0B4F55; font-size:13px; font-weight:bold; }
QLabel#etapeSuite { color:#7A9A9E; font-size:13px; }
QPushButton#segment { background:white; color:#2F5F64; border:1px solid #CFE2E4; border-radius:0;
    font-size:13px; font-weight:bold; min-height:38px; padding:0 14px; }
QPushButton#segment:hover { background:#F3F9F9; }
QPushButton#segment:checked { background:#0B4F55; color:white; border-color:#0B4F55; }
QPushButton#segment:pressed { background:#0A464C; }
QPushButton#segment[premier="true"] { border-top-left-radius:10px; border-bottom-left-radius:10px; }
QPushButton#segment[dernier="true"] { border-top-right-radius:10px; border-bottom-right-radius:10px; }
QPushButton#choixTaille { background:white; color:#0B4F55; border:1px solid #CFE2E4; border-radius:10px;
    font-size:13px; font-weight:bold; min-width:50px; min-height:38px; padding:0 6px; }
QPushButton#choixTaille:hover { border-color:#8FC7C8; }
QPushButton#choixTaille:pressed { background:#EEF6F6; }
QPushButton#choixTaille:checked { background:#0B4F55; color:white; border-color:#0B4F55; }
QFrame#mesure { background:#F6FAFA; border:1px solid #E1EEEF; border-radius:12px; }
QLabel#mesureValeur { color:#0B4F55; font-size:20px; font-weight:bold; }
QLabel#mesureNom { color:#6D8A8E; font-size:11px; font-weight:bold; }
QLabel#guideTitre { color:#6D8A8E; font-size:11px; font-weight:bold; }
QLabel#guideCase { color:#2F5F64; font-size:12px; padding:5px 8px; }
QLabel#guideCase[choisie="true"] { background:#E6F2F2; color:#0B4F55; font-weight:bold; border-radius:6px; }
QPushButton#ligneCollection { background:white; border:1px solid #E1EEEF; border-radius:12px; text-align:left; }
QPushButton#ligneCollection:hover { border-color:#8FC7C8; }
QPushButton#ligneCollection:pressed { background:#F3F9F9; }
QPushButton#ligneCollection[porte="true"] { background:#EEF6F6; border:1px solid #0B6A70; }
QPushButton#filtre { background:transparent; color:#5F8589; border:none; border-bottom:2px solid transparent;
    font-size:12px; font-weight:bold; padding:4px 6px; }
QPushButton#filtre:checked { color:#0B4F55; border-bottom:2px solid #0B4F55; }
QFrame#pieceTenue { background:white; border:1px solid #E1EEEF; border-radius:12px; }
QFrame#pieceTenue[choisie="true"] { border:1px solid #0B6A70; }
QPushButton#pastille { border:2px solid white; border-radius:11px; min-width:22px; max-width:22px;
    min-height:22px; max-height:22px; }
QPushButton#pastille:checked { border:2px solid #0B4F55; }
QPushButton#lien { background:transparent; border:none; color:#5F8589; font-size:12px; font-weight:bold; padding:0; }
QPushButton#lien:hover { color:#C0392B; }
QLabel#discret { color:#6D8A8E; font-size:12px; }
QLabel#dispoOk { color:#1E7B4F; font-size:12px; }
QLabel#dispoNon { color:#C0392B; font-size:12px; }
QLabel#etat { color:#5F8589; font-size:12px; }
QLabel#etatValide { color:#1E7B4F; font-size:12px; font-weight:bold; }
QLabel#note { color:#5F8589; font-size:12px; background:#F6FAFA; border:1px solid #E1EEEF; border-radius:12px; padding:10px; }
)";

// La feuille est posée sur l'élément lui-même : elle passe avant « QFrame#carte QLabel » de STYLE_FORMULAIRE
void styler(QWidget *racine)
{
    static const QStringList noms = {"barreActions", "etape", "etapeSuite", "segment", "choixTaille", "mesure",
                                     "mesureValeur", "mesureNom", "guideTitre", "guideCase", "ligneCollection",
                                     "filtre", "pieceTenue", "pastille", "lien", "discret", "dispoOk", "dispoNon",
                                     "etat", "etatValide", "note"};
    QList<QWidget *> tous = racine->findChildren<QWidget *>();
    tous << racine;
    for (QWidget *w : tous)
        if (noms.contains(w->objectName()) && !w->property("style").toBool()) {
            w->setStyleSheet(QString(STYLE_ESSAYAGE) + w->styleSheet());
            w->setProperty("style", true);
        }
}

void repolir(QWidget *w)
{
    w->style()->unpolish(w);
    w->style()->polish(w);
}

// Contrôle segmenté (Femme | Homme, Face | Trois-quarts | Dos)
QButtonGroup *segments(const QStringList &textes, QHBoxLayout *ligne, QObject *parent)
{
    auto *groupe = new QButtonGroup(parent);
    ligne->setSpacing(0);
    for (int i = 0; i < textes.size(); ++i) {
        auto *b = new QPushButton(textes[i]);
        b->setObjectName("segment");
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setProperty("premier", i == 0);
        b->setProperty("dernier", i == textes.size() - 1);
        groupe->addButton(b, i);
        ligne->addWidget(b);
    }
    groupe->button(0)->setChecked(true);
    return groupe;
}

QPixmap miniature(const QImage &img, int l, int h)
{
    const qreal r = qApp->devicePixelRatio();
    QPixmap pm(qRound(l * r), qRound(h * r));
    pm.setDevicePixelRatio(r);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath f;
    f.addRoundedRect(QRectF(0, 0, l, h), 9, 9);
    p.setClipPath(f);
    p.fillRect(QRectF(0, 0, l, h), QColor("#F1F5F5"));
    if (!img.isNull()) {
        const QSizeF t = QSizeF(img.size()).scaled(QSizeF(l, h), Qt::KeepAspectRatioByExpanding);
        p.drawImage(QRectF((l - t.width()) / 2, (h - t.height()) / 2, t.width(), t.height()), img, QRectF(img.rect()));
    }
    return pm;
}

int coucheDe(Essayage::Zone z)
{
    if (Essayage::zoneBas(z)) return 0;                                         // bas
    if (z == Essayage::Zone::Robe || z == Essayage::Zone::Longue || z == Essayage::Zone::Ensemble) return 2;   // haut + bas
    if (z == Essayage::Zone::Dessus) return 3;                                 // veste
    return 1;                                                                  // haut
}

// Fenêtre « Réglages IA » : l'IA utilisée (gratuite) et le jeton Hugging Face facultatif
void reglerIa(QWidget *parent)
{
    QDialog f(parent);
    QFrame *page = DevisUi::fenetreDocument(f, "Réglages de l'IA d'essayage", 620, 400, parent);
    auto *col = new QVBoxLayout(page);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(0);
    col->addWidget(creerEntete("Réglages IA", "Gratuit, sans carte bancaire", QString()));
    auto *corps = new QWidget;
    corps->setObjectName("contenuForm");
    auto *c = new QVBoxLayout(corps);
    c->setContentsMargins(28, 20, 28, 20);
    c->setSpacing(14);
    const bool surPc = MoteurLocal::disponible();
    auto *jeton = new QLineEdit(Essayage::jeton());
    jeton->setEchoMode(QLineEdit::Password);
    jeton->setPlaceholderText("Collez votre jeton (hf_…), facultatif mais conseillé");
    auto *aide = new QLabel;
    aide->setObjectName("texte");
    aide->setWordWrap(true);
    aide->setTextFormat(Qt::RichText);
    if (surPc)
        aide->setText("L'IA d'essayage FASHN VTON 1.5 (open source) est installée sur ce PC et utilise sa carte "
                      "graphique : <b>aucun paiement, aucun quota, pas besoin d'Internet</b>. Comptez environ "
                      "1 minute par article.<br><br>"
                      "Le jeton Hugging Face est facultatif : il ne sert que si l'IA de ce PC est en panne ou "
                      "pour créer un autre mannequin. L'application passe alors par la version en ligne.");
    else
        aide->setText("Aucun paiement, aucune carte bancaire. L'application utilise des IA d'essayage open source "
                      "(FASHN VTON 1.5, IDM-VTON, OOTDiffusion) hébergées gratuitement par Hugging Face. Si l'une "
                      "est saturée, la suivante prend le relais.<br><br>"
                      "Sans jeton : quelques photos par jour seulement. Avec un compte gratuit : environ "
                      "<b>10 à 15 photos par jour</b>.<br>"
                      "1. Créez un compte gratuit sur <b>huggingface.co</b> et confirmez votre e-mail.<br>"
                      "2. Bouton « Obtenir une clé » : <b>Create new token</b>, type <b>Read</b>.<br>"
                      "3. Copiez le jeton (hf_…) et collez-le ici. Il reste sur ce PC, jamais dans le code.<br><br>"
                      "Chaque photo est gardée : une tenue déjà faite ne compte plus dans le quota.");
    c->addWidget(aide);
    c->addWidget(creerChamp("Jeton Hugging Face (gratuit)", jeton));
    c->addStretch();
    col->addWidget(corps, 1);
    auto *annuler = creerBouton("Annuler", "annulerBas");
    auto *ouvrirSite = creerBouton("Obtenir une clé", "annulerBas");
    auto *ok = creerBouton("Enregistrer", "enregistrerBas");
    col->addWidget(creerBarreBas(QString(), new QLabel, {annuler, ouvrirSite, ok}));
    QObject::connect(annuler, &QPushButton::clicked, &f, &QDialog::reject);
    QObject::connect(ouvrirSite, &QPushButton::clicked, &f,
                     [] { QDesktopServices::openUrl(QUrl("https://huggingface.co/settings/tokens/new?tokenType=read")); });
    QObject::connect(ok, &QPushButton::clicked, &f, [&] { Essayage::setJeton(jeton->text()); f.accept(); });
    f.exec();
}

// Dernier corps choisi (proposé à la prochaine ouverture)
QString g_genre = "Femme";
QString g_haut = "M";
QString g_bas;

} // namespace

//  LE STUDIO (photo générée)

Studio::Studio(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(360, 480);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setCursor(Qt::OpenHandCursor);

    // Fondu enchaîné : 240 ms, sortie douce (la nouvelle photo répond tout de suite)
    m_animFondu = new QVariantAnimation(this);
    m_animFondu->setStartValue(0.0);
    m_animFondu->setEndValue(1.0);
    m_animFondu->setDuration(240);
    m_animFondu->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_animFondu, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_fondu = v.toDouble();
        update();
    });

    // Barre de progression : mouvement continu, donc linéaire
    m_animBarre = new QVariantAnimation(this);
    m_animBarre->setStartValue(0.0);
    m_animBarre->setEndValue(1.0);
    m_animBarre->setDuration(1400);
    m_animBarre->setLoopCount(-1);
    connect(m_animBarre, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_phase = v.toDouble();
        update();
    });

    // Retour en place après un glisser trop court (amorti, sans rebond)
    m_animRetour = new QVariantAnimation(this);
    m_animRetour->setDuration(260);
    m_animRetour->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_animRetour, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_decalage = v.toDouble();
        update();
    });

    // Vue 3D : tour de présentation, puis élan quand on lâche la souris
    m_animTour = new QVariantAnimation(this);
    connect(m_animTour, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_angle = v.toDouble();
        montrerImage();
    });
}

namespace {
// Bords gauche et droit de la photo fondus en transparence : la photo se fond dans le décor flou
QImage adoucirBords(const QImage &photo)
{
    if (photo.isNull())
        return photo;
    QImage r = photo.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter p(&r);
    p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
    const double l = r.width() * 0.07;
    QLinearGradient g(0, 0, r.width(), 0);
    g.setColorAt(0, QColor(0, 0, 0, 0));
    g.setColorAt(l / r.width(), QColor(0, 0, 0, 255));
    g.setColorAt(1 - l / r.width(), QColor(0, 0, 0, 255));
    g.setColorAt(1, QColor(0, 0, 0, 0));
    p.fillRect(r.rect(), g);
    return r;
}
} // namespace

void Studio::arreterTour()
{
    m_animTour->stop();
    m_tour.clear();
    m_dossierTour.clear();
    m_imageMontree = -1;
}

bool Studio::setTour(const QString &dossier, bool presenter, double angle)
{
    if (dossier == m_dossierTour && enTour())
        return true;
    QList<QByteArray> images;
    for (const QString &f : QDir(dossier).entryList({"*.jpg"}, QDir::Files, QDir::Name)) {
        QFile fichier(dossier + "/" + f);
        if (fichier.open(QIODevice::ReadOnly))
            images << fichier.readAll();
    }
    if (images.size() < 24)
        return false;
    arreterTour();
    m_message.clear();
    m_tour = images;
    m_dossierTour = dossier;
    m_angle = angle;
    m_ancienne = m_fondAncienne = m_douxAncienne = QImage();
    m_animFondu->stop();
    m_fondu = 1.0;
    m_fondPhoto = QImage::fromData(m_tour.first()).scaled(12, 16, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    montrerImage();
    if (presenter) {
        m_animTour->setDuration(3600);
        m_animTour->setEasingCurve(QEasingCurve::InOutCubic);
        m_animTour->setStartValue(m_angle);
        m_animTour->setEndValue(m_angle + m_tour.size());
        m_animTour->start();
    }
    return true;
}

void Studio::montrerImage()
{
    if (!enTour())
        return;
    const int n = int(m_tour.size());
    const int i = ((qRound(m_angle) % n) + n) % n;
    if (i != m_imageMontree) {
        m_imageMontree = i;
        m_photo = QImage::fromData(m_tour[i]);
        m_douxPhoto = adoucirBords(m_photo);
    }
    update();
}

void Studio::tourner(double images)
{
    if (!enTour())
        return;
    m_aTourne = true;
    m_animTour->stop();
    m_animTour->setDuration(320);
    m_animTour->setEasingCurve(QEasingCurve::OutCubic);
    m_animTour->setStartValue(m_angle);
    m_animTour->setEndValue(m_angle + images);
    m_animTour->start();
}

void Studio::keyPressEvent(QKeyEvent *e)
{
    if (enTour() && (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right))
        tourner(e->key() == Qt::Key_Right ? 10 : -10);
    else
        QWidget::keyPressEvent(e);
}

void Studio::setPhoto(const QImage &photo)
{
    arreterTour();
    m_message.clear();
    if (photo.cacheKey() == m_photo.cacheKey())
        return;
    m_ancienne = m_photo;
    m_photo = photo;
    m_fondAncienne = m_fondPhoto;
    m_fondPhoto = photo.isNull() ? QImage() : photo.scaled(12, 16, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    m_douxAncienne = m_douxPhoto;
    m_douxPhoto = adoucirBords(photo);
    m_animFondu->stop();
    m_fondu = m_ancienne.isNull() ? 0.0 : 0.0;
    m_animFondu->start();
}

void Studio::setChargement(bool enCours, const QString &texte)
{
    m_chargement = enCours;
    m_texteChargement = texte;
    if (enCours)
        m_animBarre->start();
    else
        m_animBarre->stop();
    update();
}

void Studio::setMessage(const QString &message)
{
    m_message = message;
    if (!message.isEmpty()) {
        arreterTour();
        m_ancienne = QImage();
        m_photo = QImage();
    }
    update();
}

void Studio::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    // Fond du studio : gris chaud très clair, comme un fond de prise de vue
    QPainterPath cadre;
    cadre.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 14, 14);
    QLinearGradient fond(0, 0, 0, height());
    fond.setColorAt(0, QColor("#F4F4F2"));
    fond.setColorAt(1, QColor("#E9EBEA"));
    p.fillPath(cadre, fond);

    // La photo occupe tout le cadre : elle est entière (aucune partie du corps coupée) et, sur les côtés,
    // le décor du studio est prolongé par la même photo très floutée (aucune marge grise visible).
    const QRectF zone = QRectF(rect()).translated(m_decalage, 0);
    auto dessiner = [&](const QImage &img, const QImage &fondFlou, double opacite) {
        if (img.isNull() || opacite <= 0)
            return;
        p.save();
        p.setClipPath(cadre);
        p.setOpacity(opacite);
        if (!fondFlou.isNull()) {   // fond : la photo étirée pour couvrir tout le cadre, floue
            const QSizeF c = QSizeF(img.size()).scaled(zone.size(), Qt::KeepAspectRatioByExpanding);
            p.drawImage(QRectF(zone.center().x() - c.width() / 2, zone.center().y() - c.height() / 2,
                               c.width(), c.height()), fondFlou);
        }
        const QSizeF s = QSizeF(img.size()).scaled(zone.size(), Qt::KeepAspectRatio);
        const bool bandes = s.width() < zone.width() - 2;   // fond flou visible sur les côtés : bords fondus
        p.drawImage(QRectF(zone.center().x() - s.width() / 2, zone.center().y() - s.height() / 2, s.width(), s.height()),
                    bandes ? (&img == &m_photo ? m_douxPhoto : m_douxAncienne) : img);
        p.restore();
    };
    const double attenue = m_chargement ? 0.55 : 1.0;   // pendant la génération, la photo actuelle reste visible
    dessiner(m_ancienne, m_fondAncienne, (1.0 - m_fondu) * attenue);
    dessiner(m_photo, m_fondPhoto, m_fondu * attenue);

    if (m_photo.isNull() && m_ancienne.isNull()) {
        p.setPen(QColor("#6D8A8E"));
        QFont f = font();
        f.setPointSizeF(10.5);
        p.setFont(f);
        p.drawText(rect().adjusted(40, 0, -40, 0), Qt::AlignCenter | Qt::TextWordWrap,
                   m_message.isEmpty() ? QString("La photo apparaîtra ici.") : m_message);
    }

    // Vue 3D : aide discrète, jusqu'au premier geste
    if (enTour() && !m_aTourne && !m_chargement) {
        QFont f = font();
        f.setPointSizeF(9.5);
        p.setFont(f);
        const QRectF bulle(width() / 2.0 - 130, height() - 46, 260, 28);
        p.setBrush(QColor(255, 255, 255, 230));
        p.setPen(QPen(QColor("#E1EEEF"), 1));
        p.drawRoundedRect(bulle, 14, 14);
        p.setPen(QColor("#2F5F64"));
        p.drawText(bulle, Qt::AlignCenter, Langue::tr("Glissez la souris pour faire tourner"));
    }

    // Génération : fine barre en haut + texte discret
    if (m_chargement) {
        const QRectF piste(24, 18, width() - 48, 3);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(11, 79, 85, 30));
        p.drawRoundedRect(piste, 1.5, 1.5);
        const double l = piste.width() * 0.28;
        const double x = piste.left() - l + (piste.width() + l) * m_phase;
        p.save();
        p.setClipRect(piste);
        p.setBrush(QColor("#0B6A70"));
        p.drawRoundedRect(QRectF(x, piste.top(), l, piste.height()), 1.5, 1.5);
        p.restore();
        if (!m_texteChargement.isEmpty()) {
            QFont f = font();
            f.setPointSizeF(9.5);
            p.setFont(f);
            const QRectF bulle(width() / 2.0 - 130, height() - 46, 260, 28);
            p.setBrush(QColor(255, 255, 255, 230));
            p.setPen(QPen(QColor("#E1EEEF"), 1));
            p.drawRoundedRect(bulle, 14, 14);
            p.setPen(QColor("#2F5F64"));
            p.drawText(bulle, Qt::AlignCenter, m_texteChargement);
        }
    }
}

void Studio::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && !m_photo.isNull() && quandDoubleClic)
        quandDoubleClic();
}

// ---------- Plein écran ----------
namespace {
class VuePleinEcran : public QWidget
{
public:
    explicit VuePleinEcran(const QImage &photo) : m_photo(photo)
    {
        m_fond = photo.scaled(12, 16, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        m_doux = adoucirBords(photo);
        setCursor(Qt::PointingHandCursor);
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QSizeF c = QSizeF(m_photo.size()).scaled(size(), Qt::KeepAspectRatioByExpanding);
        p.drawImage(QRectF((width() - c.width()) / 2, (height() - c.height()) / 2, c.width(), c.height()), m_fond);
        const QSizeF s = QSizeF(m_photo.size()).scaled(size(), Qt::KeepAspectRatio);
        p.drawImage(QRectF((width() - s.width()) / 2, (height() - s.height()) / 2, s.width(), s.height()), m_doux);
        // rappel discret, en bas
        QFont f = font();
        f.setPointSizeF(9.5);
        p.setFont(f);
        const QRectF bulle(width() / 2.0 - 120, height() - 52, 240, 30);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 215));
        p.drawRoundedRect(bulle, 15, 15);
        p.setPen(QColor("#2F5F64"));
        p.drawText(bulle, Qt::AlignCenter, "Échap ou clic pour revenir");
    }
    void mousePressEvent(QMouseEvent *) override { window()->close(); }
    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->key() == Qt::Key_Escape || e->key() == Qt::Key_Space || e->key() == Qt::Key_Return)
            window()->close();
    }
private:
    QImage m_photo, m_fond, m_doux;
};
} // namespace

void pleinEcran(QWidget *parent, const QImage &photo)
{
    if (photo.isNull())
        return;
    QDialog f(parent, Qt::FramelessWindowHint | Qt::Window);
    auto *l = new QVBoxLayout(&f);
    l->setContentsMargins(0, 0, 0, 0);
    auto *vue = new VuePleinEcran(photo);
    l->addWidget(vue);
    vue->setFocus();
    if (parent && parent->screen())
        f.setGeometry(parent->screen()->geometry());
    f.showFullScreen();
    f.exec();
}

void pleinEcranTour(QWidget *parent, const QString &dossier, double angle)
{
    QDialog f(parent, Qt::FramelessWindowHint | Qt::Window);
    auto *l = new QVBoxLayout(&f);
    l->setContentsMargins(0, 0, 0, 0);
    auto *vue = new Studio;
    if (!vue->setTour(dossier, false, angle))
        return;
    vue->setFocusPolicy(Qt::StrongFocus);
    vue->quandDoubleClic = [&f] { f.close(); };
    l->addWidget(vue);
    if (parent && parent->screen())
        f.setGeometry(parent->screen()->geometry());
    f.showFullScreen();
    vue->setFocus();
    f.exec();   // Échap ferme la fenêtre
}

// Glisser horizontal : la photo suit la souris (avec résistance au-delà de 60 px),
// un geste assez long ou assez rapide change de vue, sinon la photo revient en place.
void Studio::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton || m_photo.isNull())
        return;
    m_animRetour->stop();   // on peut rattraper la photo pendant son retour
    m_animTour->stop();
    m_departAngle = m_angle;
    m_glisse = true;
    m_departX = e->position().x() - m_decalage;
    m_dernierX = e->position().x();
    m_dernierT = QDateTime::currentMSecsSinceEpoch();
    m_vitesse = 0;
    setCursor(Qt::ClosedHandCursor);
}

void Studio::mouseMoveEvent(QMouseEvent *e)
{
    if (!m_glisse)
        return;
    if (enTour()) {   // la tenue suit la souris : la largeur du corps glissée = un demi-tour environ
        const qint64 t = QDateTime::currentMSecsSinceEpoch();
        const double x = e->position().x();
        if (t > m_dernierT)
            m_vitesse = 0.6 * (x - m_dernierX) / double(t - m_dernierT) + 0.4 * m_vitesse;
        m_dernierX = x;
        m_dernierT = t;
        if (qAbs(x - m_departX) > 3)
            m_aTourne = true;
        m_angle = m_departAngle + (x - m_departX) * m_tour.size() / (height() * 0.75);
        montrerImage();
        return;
    }
    const double brut = e->position().x() - m_departX;
    const double limite = 60, d = width();
    const double depasse = qAbs(brut) - limite;
    m_decalage = depasse <= 0 ? brut
                              : (brut > 0 ? 1 : -1) * (limite + (depasse * d * 0.55) / (d + 0.55 * depasse));
    const qint64 maintenant = QDateTime::currentMSecsSinceEpoch();
    if (maintenant > m_dernierT)
        m_vitesse = (e->position().x() - m_dernierX) / double(maintenant - m_dernierT);   // px / ms
    m_dernierX = e->position().x();
    m_dernierT = maintenant;
    update();
}

void Studio::mouseReleaseEvent(QMouseEvent *)
{
    if (!m_glisse)
        return;
    m_glisse = false;
    setCursor(Qt::OpenHandCursor);
    if (enTour()) {   // élan : la rotation ralentit toute seule, sauf si la souris s'est arrêtée avant de lâcher
        if (QDateTime::currentMSecsSinceEpoch() - m_dernierT < 60 && qAbs(m_vitesse) > 0.15) {
            const double elan = qBound(-60.0, m_vitesse * 220 * m_tour.size() / (height() * 0.75), 60.0);
            m_animTour->setDuration(900);
            m_animTour->setEasingCurve(QEasingCurve::OutCubic);
            m_animTour->setStartValue(m_angle);
            m_animTour->setEndValue(m_angle + elan);
            m_animTour->start();
        }
        return;
    }
    const bool change = qAbs(m_decalage) > 70 || qAbs(m_vitesse) > 0.5;
    const int sens = (m_decalage + m_vitesse * 100) < 0 ? 1 : -1;
    m_animRetour->setStartValue(m_decalage);
    m_animRetour->setEndValue(0.0);
    m_animRetour->start();
    if (change && quandGlisse && qAbs(m_decalage) > 8)
        quandGlisse(sens);
}

//  LA FENÊTRE D'ESSAYAGE

Resultat ouvrir(QWidget *parent, int idProduit, const QString &couleurCode)
{
    Resultat resultat;

    QString erreur;
    const QList<Produit> collection = Produit::lister(&erreur);
    Produit depart;   // vide si la fenêtre est ouverte depuis la page Produits
    for (const Produit &p : collection)
        if (p.id() == idProduit)
            depart = p;

    QDialog fenetre(parent);
    QDialog *dlg = &fenetre;
    QFrame *page = DevisUi::fenetreDocument(fenetre, "Essayage", 1380, 880, parent);
    styleFusion(page);

    auto *entete = creerEntete("Essayage", "Photos d'essayage réalistes pour le catalogue et le marketing",
                               depart.id() ? QString("PRD-%1").arg(depart.id(), 4, 10, QChar('0')) : QString());

    // ---------- Barre d'actions en haut ----------
    auto *barre = new QFrame;
    barre->setObjectName("barreActions");
    auto *ligneBarre = new QHBoxLayout(barre);
    ligneBarre->setContentsMargins(28, 10, 28, 10);
    ligneBarre->setSpacing(10);
    auto *etape1 = new QLabel("1  Corps");
    auto *etape2 = new QLabel("2  Studio");
    auto *btnCorps = creerBouton("Changer de corps", "annulerBas");
    auto *btnRetirer = creerBouton("Tout retirer", "annulerBas");
    auto *btnCle = creerBouton("Réglages IA", "annulerBas");
    auto *btnFiche = creerBouton("Voir la fiche", "annulerBas");
    auto *btnDevis = creerBouton("Faire un devis", "enregistrerBas");
    auto *btnFermer = creerBouton("Fermer", "annulerBas");
    ligneBarre->addWidget(etape1);
    ligneBarre->addSpacing(18);
    ligneBarre->addWidget(etape2);
    ligneBarre->addStretch();
    for (QPushButton *b : {btnCorps, btnRetirer, btnCle, btnFiche, btnDevis, btnFermer})
        ligneBarre->addWidget(b);
#ifndef AVEC_COMMANDE
    btnDevis->hide();   // module Produit seul : pas de devis
#endif

    auto *pile = new QStackedWidget;

    //  ÉTAPE 1 : le corps (genre, taille des hauts, taille des pantalons) + guide des tailles
    auto *pageCorps = new QWidget;
    pageCorps->setObjectName("contenuForm");
    auto *ligneCorps = new QHBoxLayout(pageCorps);
    ligneCorps->setContentsMargins(40, 26, 40, 26);
    ligneCorps->setSpacing(22);

    auto *carteCorps = creerCarte("Le corps");
    auto *cc = corpsCarte(carteCorps);
    auto *intro = new QLabel(depart.id() ? QString("Article à essayer : <b>%1</b> · %2")
                                               .arg(depart.nom().toHtmlEscaped(), depart.categorie().toHtmlEscaped())
                                         : QString("Choisissez le corps, puis les articles de la collection à essayer."));
    intro->setObjectName("texte");
    intro->setWordWrap(true);
    cc->addWidget(intro);

    auto *ligneGenre = new QHBoxLayout;
    QButtonGroup *groupeGenre = segments({"Femme", "Homme"}, ligneGenre, dlg);
    const QString genreDepart = (depart.genre() == "Femme" || depart.genre() == "Homme") ? depart.genre() : g_genre;
    groupeGenre->button(genreDepart == "Homme" ? 1 : 0)->setChecked(true);
    auto *zoneGenre = new QWidget;
    ligneGenre->setContentsMargins(0, 0, 0, 0);
    zoneGenre->setLayout(ligneGenre);
    zoneGenre->setMaximumWidth(320);
    cc->addWidget(creerChamp("Genre", zoneGenre));

    // Deux rangées de tailles, reconstruites quand le genre change
    auto *zoneHauts = new QWidget;
    auto *ligneHauts = new QHBoxLayout(zoneHauts);
    ligneHauts->setContentsMargins(0, 0, 0, 0);
    ligneHauts->setSpacing(6);
    auto *zoneBas = new QWidget;
    auto *ligneBas = new QHBoxLayout(zoneBas);
    ligneBas->setContentsMargins(0, 0, 0, 0);
    ligneBas->setSpacing(6);
    const bool departPantalon = depart.id() && Essayage::estPantalon(depart);
    auto *champHauts = creerChamp(departPantalon || !depart.id() ? "Taille des hauts" : "Taille des hauts · pour cet article",
                                  zoneHauts);
    auto *champBas = creerChamp(departPantalon ? "Taille du pantalon · pour cet article" : "Taille des pantalons", zoneBas);
    if (departPantalon) {   // l'article est un pantalon : sa taille en premier
        cc->addWidget(champBas);
        cc->addWidget(champHauts);
    } else {
        cc->addWidget(champHauts);
        cc->addWidget(champBas);
    }
    auto groupeHauts = std::make_shared<QButtonGroup *>(nullptr);
    auto groupeBas = std::make_shared<QButtonGroup *>(nullptr);
    auto basTouche = std::make_shared<bool>(!g_bas.isEmpty());

    // Mesures du corps (4 cases)
    auto *ligneMesures = new QHBoxLayout;
    ligneMesures->setSpacing(10);
    QList<QLabel *> valeursMesures;
    for (const QString &nom : {QString("POITRINE"), QString("TAILLE"), QString("HANCHES"), QString("STATURE")}) {
        auto *caseM = new QFrame;
        caseM->setObjectName("mesure");
        auto *v = new QVBoxLayout(caseM);
        v->setContentsMargins(14, 10, 14, 10);
        v->setSpacing(2);
        auto *valeur = new QLabel;
        valeur->setObjectName("mesureValeur");
        auto *libelle = new QLabel(nom);
        libelle->setObjectName("mesureNom");
        v->addWidget(valeur);
        v->addWidget(libelle);
        ligneMesures->addWidget(caseM, 1);
        valeursMesures << valeur;
    }
    cc->addSpacing(4);
    cc->addLayout(ligneMesures);
    auto *note = new QLabel("Le visage n'apparaît jamais : la photo est cadrée sous le menton. Ce qui n'est pas "
                            "couvert par les articles porte une tenue de base blanche (t-shirt et pantalon).");
    note->setObjectName("note");
    note->setWordWrap(true);
    cc->addWidget(note);
    auto *btnContinuer = creerBouton("Continuer", "enregistrerBas");
    cc->addWidget(btnContinuer, 0, Qt::AlignRight);
    cc->addStretch();

    // Guide des tailles (tableau du genre choisi, lignes choisies en surbrillance)
    auto *carteGuide = creerCarte("Guide des tailles");
    auto *zoneGuide = new QWidget;
    auto *grilleGuide = new QGridLayout(zoneGuide);
    grilleGuide->setContentsMargins(0, 0, 0, 0);
    grilleGuide->setHorizontalSpacing(4);
    grilleGuide->setVerticalSpacing(2);
    corpsCarte(carteGuide)->addWidget(zoneGuide);
    auto *sourceGuide = new QLabel("Mesures du corps en cm, d'après les guides des enseignes européennes "
                                   "(H&M, Zara, Primark). Pantalons homme : tour de taille en pouces.");
    sourceGuide->setObjectName("discret");
    sourceGuide->setWordWrap(true);
    corpsCarte(carteGuide)->addWidget(sourceGuide);
    corpsCarte(carteGuide)->addStretch();

    ligneCorps->addWidget(carteCorps, 3);
    ligneCorps->addWidget(carteGuide, 2);

    auto genreChoisi = [=]() { return groupeGenre->checkedId() == 1 ? QString("Homme") : QString("Femme"); };
    auto lireCorps = [=]() {
        const QString haut = *groupeHauts && (*groupeHauts)->checkedButton() ? (*groupeHauts)->checkedButton()->text() : "M";
        const QString bas = *groupeBas && (*groupeBas)->checkedButton() ? (*groupeBas)->checkedButton()->text() : QString();
        return Essayage::morphologie(genreChoisi(), haut, bas);
    };
    auto majMesures = std::make_shared<std::function<void()>>();
    *majMesures = [=]() {
        const Essayage::Morphologie m = lireCorps();
        valeursMesures[0]->setText(QString::number(qRound(m.poitrine())));
        valeursMesures[1]->setText(QString::number(qRound(m.tourTaille())));
        valeursMesures[2]->setText(QString::number(qRound(m.hanches())));
        valeursMesures[3]->setText(QString::number(qRound(m.stature)));
        // guide des tailles
        while (QLayoutItem *it = grilleGuide->takeAt(0)) {
            if (it->widget()) it->widget()->deleteLater();
            delete it;
        }
        int ligne = 0;
        auto entete = [&](const QStringList &cols) {
            for (int c = 0; c < cols.size(); ++c) {
                auto *l = new QLabel(cols[c]);
                l->setObjectName("guideTitre");
                grilleGuide->addWidget(l, ligne, c);
            }
            ++ligne;
        };
        auto rangee = [&](const QStringList &cols, bool choisie) {
            for (int c = 0; c < cols.size(); ++c) {
                auto *l = new QLabel(cols[c]);
                l->setObjectName("guideCase");
                l->setProperty("choisie", choisie);
                grilleGuide->addWidget(l, ligne, c);
            }
            ++ligne;
        };
        entete({"HAUTS", "POITRINE", "TAILLE", "HANCHES"});
        for (const Essayage::Taille &t : Essayage::taillesHauts(m.genre))
            rangee({t.libelle, QString::number(qRound(t.poitrine)), QString::number(qRound(t.tourTaille)),
                    QString::number(qRound(t.hanches))}, t.libelle == m.haut.libelle);
        auto *espace = new QLabel;
        espace->setFixedHeight(10);
        grilleGuide->addWidget(espace, ligne++, 0);
        entete({"PANTALONS", "LETTRE", "TAILLE", "HANCHES"});
        for (const Essayage::Taille &t : Essayage::taillesPantalons(m.genre))
            rangee({t.libelle, t.lettre, QString::number(qRound(t.tourTaille)), QString::number(qRound(t.hanches))},
                   t.libelle == m.bas.libelle);
        styler(zoneGuide);
    };
    // Rangées de tailles du genre choisi
    auto construireTailles = [=](bool garder) {
        const QString genre = genreChoisi();
        const QString hautActuel = garder && *groupeHauts && (*groupeHauts)->checkedButton()
                                       ? (*groupeHauts)->checkedButton()->text() : g_haut;
        for (auto *zoneEtLigne : {ligneHauts, ligneBas})
            while (QLayoutItem *it = zoneEtLigne->takeAt(0)) {
                if (it->widget()) it->widget()->deleteLater();
                delete it;
            }
        if (*groupeHauts) (*groupeHauts)->deleteLater();
        if (*groupeBas) (*groupeBas)->deleteLater();
        *groupeHauts = new QButtonGroup(dlg);
        *groupeBas = new QButtonGroup(dlg);
        auto remplir = [&](QHBoxLayout *ligne, QButtonGroup *groupe, const QList<Essayage::Taille> &liste,
                           const QString &choisie, const QString &secours) {
            for (int i = 0; i < liste.size(); ++i) {
                auto *b = new QPushButton(liste[i].libelle);
                b->setObjectName("choixTaille");
                b->setCheckable(true);
                b->setCursor(Qt::PointingHandCursor);
                if (depart.id()) {
                    const int n = Essayage::piecesDeLaTaille(depart, couleurCode, liste[i].lettre);
                    b->setToolTip(QString("Taille %1 · ").arg(liste[i].lettre)
                                  + (n > 0 ? QString("%1 pièce(s) par paquet de cet article").arg(n)
                                           : QString("absente du paquet de cet article")));
                } else {
                    b->setToolTip("Taille " + liste[i].lettre);
                }
                groupe->addButton(b, i);
                ligne->addWidget(b);
                if (liste[i].libelle == choisie)
                    b->setChecked(true);
            }
            ligne->addStretch();
            if (!groupe->checkedButton()) {
                int i = 0;
                for (int k = 0; k < liste.size(); ++k)
                    if (liste[k].libelle == secours) i = k;
                groupe->button(i)->setChecked(true);
            }
        };
        const QList<Essayage::Taille> hauts = Essayage::taillesHauts(genre);
        remplir(ligneHauts, *groupeHauts, hauts, hautActuel, "M");
        const QString lettre = (*groupeHauts)->checkedButton()->text();
        const QString basSuggere = Essayage::pantalonPourHaut(genre, lettre);
        remplir(ligneBas, *groupeBas, Essayage::taillesPantalons(genre), *basTouche ? g_bas : basSuggere, basSuggere);
        // choisir un haut propose le pantalon de la même lettre, tant que le pantalon n'a pas été choisi à la main
        QObject::connect(*groupeHauts, &QButtonGroup::buttonClicked, dlg, [=](QAbstractButton *b) {
            if (!*basTouche) {
                const QString s = Essayage::pantalonPourHaut(genreChoisi(), b->text());
                for (QAbstractButton *x : (*groupeBas)->buttons())
                    if (x->text() == s) x->setChecked(true);
            }
            (*majMesures)();
        });
        QObject::connect(*groupeBas, &QButtonGroup::buttonClicked, dlg, [=] {
            *basTouche = true;
            (*majMesures)();
        });
        styler(zoneHauts);
        styler(zoneBas);
        (*majMesures)();
    };
    QObject::connect(groupeGenre, &QButtonGroup::idClicked, dlg, [=] {
        *basTouche = false;
        construireTailles(true);
    });

    //  ÉTAPE 2 : le studio (collection | photo | ma tenue)
    auto *pageStudio = new QWidget;
    pageStudio->setObjectName("contenuForm");
    auto *ligneStudio = new QHBoxLayout(pageStudio);
    ligneStudio->setContentsMargins(24, 18, 24, 18);
    ligneStudio->setSpacing(18);

    // ---- Collection ----
    auto *infoCollection = new QLabel;
    infoCollection->setObjectName("infoCarte");
    auto *carteCollection = creerCarte("Collection", infoCollection);
    carteCollection->setFixedWidth(330);
    auto *ccol = corpsCarte(carteCollection);
    auto *recherche = new QLineEdit;
    recherche->setPlaceholderText("Rechercher un article");
    recherche->setClearButtonEnabled(true);
    ccol->addWidget(recherche);
    auto *ligneFiltres = new QHBoxLayout;
    ligneFiltres->setSpacing(4);
    auto *groupeFiltres = new QButtonGroup(dlg);
    const QStringList filtres = {"Tout", "Hauts", "Bas", "Robes", "Vestes"};
    for (int i = 0; i < filtres.size(); ++i) {
        auto *b = new QPushButton(filtres[i]);
        b->setObjectName("filtre");
        b->setCheckable(true);
        b->setChecked(i == 0);
        b->setCursor(Qt::PointingHandCursor);
        groupeFiltres->addButton(b, i);
        ligneFiltres->addWidget(b);
    }
    ligneFiltres->addStretch();
    ccol->addLayout(ligneFiltres);
    auto *listeWidget = new QWidget;
    listeWidget->setObjectName("contenuForm");
    auto *liste = new QVBoxLayout(listeWidget);
    liste->setContentsMargins(0, 0, 6, 0);
    liste->setSpacing(8);
    auto *defile = new QScrollArea;
    defile->setObjectName("defileForm");
    defile->setWidgetResizable(true);
    defile->setFrameShape(QFrame::NoFrame);
    defile->setWidget(listeWidget);
    ccol->addWidget(defile, 1);

    // ---- Studio ----
    auto *zoneVues = new QWidget;
    auto *ligneVues = new QHBoxLayout(zoneVues);
    ligneVues->setContentsMargins(0, 0, 0, 0);
    QButtonGroup *groupeVues = segments({"Face", "Trois-quarts", "Dos", "3D"}, ligneVues, dlg);
    groupeVues->button(3)->setToolTip("La tenue en 3D, à faire tourner avec la souris (environ 1 minute 30, plus les photos de face et de dos)");
    if (!MoteurLocal::tourDisponible()) {
        groupeVues->button(3)->hide();
        groupeVues->button(2)->setProperty("dernier", true);
    }
    auto *carteStudio = creerCarte("Photo d'essayage", zoneVues);
    auto *cs = corpsCarte(carteStudio);
    auto *studio = new Studio;
    cs->addWidget(studio, 1);
    auto *ligneEtat = new QHBoxLayout;
    auto *etat = new QLabel;
    etat->setObjectName("etat");
    etat->setWordWrap(true);
    auto *btnRefaire = creerBouton("Refaire", "annulerBas");
    btnRefaire->setToolTip("Nouvelle photo pour cette tenue (nouvelle requête)");
    auto *btnExporter = creerBouton("Exporter", "annulerBas");
    auto *btnPleinEcran = creerBouton("Plein écran", "annulerBas");
    btnPleinEcran->setToolTip("Voir la photo en grand (ou double-clic sur la photo)");
    auto *btnValider = creerBouton("Valider", "enregistrerBas");
    btnValider->setToolTip("La photo est correcte : elle est gardée dans le dossier images_marketing");
    ligneEtat->addWidget(etat, 1);
    for (QPushButton *b : {btnPleinEcran, btnRefaire, btnExporter, btnValider})
        ligneEtat->addWidget(b);
    cs->addLayout(ligneEtat);

    // ---- Ma tenue ----
    auto *infoTenue = new QLabel;
    infoTenue->setObjectName("infoCarte");
    auto *carteTenue = creerCarte("Ma tenue", infoTenue);
    carteTenue->setFixedWidth(330);
    auto *ct = corpsCarte(carteTenue);
    auto *zoneTenue = new QWidget;
    auto *listeTenue = new QVBoxLayout(zoneTenue);
    listeTenue->setContentsMargins(0, 0, 0, 0);
    listeTenue->setSpacing(10);
    ct->addWidget(zoneTenue);
    ct->addStretch();
    auto *corpsResume = new QLabel;
    corpsResume->setObjectName("discret");
    corpsResume->setWordWrap(true);
    ct->addWidget(corpsResume);
    auto *totalTenue = new QLabel;
    totalTenue->setObjectName("totalLigne");
    ct->addWidget(totalTenue);

    ligneStudio->addWidget(carteCollection);
    ligneStudio->addWidget(carteStudio, 1);
    ligneStudio->addWidget(carteTenue);

    pile->addWidget(pageCorps);
    pile->addWidget(pageStudio);
    auto *principal = new QVBoxLayout(page);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    principal->addWidget(entete);
    principal->addWidget(barre);
    principal->addWidget(pile, 1);

    //  ÉTAT ET LOGIQUE
    auto corps = std::make_shared<Essayage::Morphologie>();
    auto tenue = std::make_shared<QMap<int, Essayage::Piece>>();   // couche -> article
    auto choisie = std::make_shared<int>(-1);                       // pièce du devis / de la fiche
    auto cleActuelle = std::make_shared<QString>();
    auto photos = std::make_shared<QHash<int, QImage>>();          // photos des articles (lues une fois)
    auto lignes = std::make_shared<QList<QPair<QPushButton *, Produit>>>();
    auto *generateur = new GenerateurEssayage(dlg);
    MoteurLocal::instance().preparer();   // l'IA se charge pendant le choix du corps
    auto *attente = new QTimer(dlg);   // regroupe les clics rapides : une seule requête
    attente->setSingleShot(true);
    attente->setInterval(450);

    auto photoDe = [photos](const Produit &p) {
        if (!photos->contains(p.id()))
            photos->insert(p.id(), p.image().isEmpty() ? QImage() : QImage(cheminImage(p.image())));
        return photos->value(p.id());
    };
    auto enTrois = [=]() { return groupeVues->checkedId() == 3; };   // vue 3D : faite à partir de la face et du dos
    auto vue = [=]() { return enTrois() ? Essayage::Vue::Face : Essayage::Vue(groupeVues->checkedId()); };
    auto listeTenueOrdonnee = [=]() {
        QList<Essayage::Piece> l;
        for (int c : {0, 2, 1, 3})   // du bas vers le dessus : l'essayage pose les articles un par un
            if (tenue->contains(c)) l << tenue->value(c);
        return l;
    };

    auto majBoutons = std::make_shared<std::function<void()>>();
    auto majTenue = std::make_shared<std::function<void()>>();
    auto majCollection = std::make_shared<std::function<void()>>();
    auto demanderPhoto = std::make_shared<std::function<void(bool)>>();
    auto ajouter = std::make_shared<std::function<void(const Produit &, const QString &)>>();

    *majBoutons = [=]() {
        const bool surStudio = pile->currentIndex() == 1;
        etape1->setObjectName(surStudio ? "etapeSuite" : "etape");
        etape2->setObjectName(surStudio ? "etape" : "etapeSuite");
        etape1->setProperty("style", false);
        etape2->setProperty("style", false);
        etape1->setStyleSheet(QString());
        etape2->setStyleSheet(QString());
        styler(etape1);
        styler(etape2);
        for (QPushButton *b : {btnCorps, btnRetirer, btnFiche, btnDevis})
            b->setVisible(surStudio);
        btnRetirer->setEnabled(!tenue->isEmpty());
        btnFiche->setEnabled(tenue->contains(*choisie));
        btnDevis->setEnabled(tenue->contains(*choisie));
        const bool calcul = attente->isActive() || generateur->enCours();   // la photo affichée est encore l'ancienne
        const bool aPhoto = !studio->photo().isNull() && !calcul && enTrois() == studio->enTour();
        btnExporter->setVisible(aPhoto);
        btnPleinEcran->setVisible(aPhoto);
        btnValider->setVisible(aPhoto && !enTrois() && !Essayage::estValidee(*cleActuelle));
        btnRefaire->setVisible(!calcul && !studio->photo().isNull());
    };

    // Photo de la tenue actuelle : relue dans le cache, sinon demandée à l'IA
    *demanderPhoto = [=](bool forcer) {
        const QList<Essayage::Piece> l = listeTenueOrdonnee();
        const QString dossier3d = Essayage::dossierCache() + "/3d_" + Essayage::cle(*corps, l, Essayage::Vue::Face);
        Essayage::Vue v = vue();
        if (forcer)   // la vue 3D vient des photos : elle est refaite avec elles
            QDir(dossier3d).removeRecursively();
        if (enTrois()) {
            const QString cleFace = Essayage::cle(*corps, l, Essayage::Vue::Face);
            const QString cleDos = Essayage::cle(*corps, l, Essayage::Vue::Dos);
            const QImage face = Essayage::lireCache(cleFace), dos = Essayage::lireCache(cleDos);
            etat->setObjectName("etat");
            repolir(etat);
            if (!forcer && studio->setTour(dossier3d)) {
                generateur->annuler();
                attente->stop();
                *cleActuelle = dossier3d;
                studio->setChargement(false);
                etat->setText("Glissez la souris de gauche à droite pour faire tourner la tenue.");
                (*majBoutons)();
                return;
            }
            if (!face.isNull() && !dos.isNull()) {
                attente->stop();
                *cleActuelle = dossier3d;
                if (studio->photo().isNull() || !studio->enTour())
                    studio->setPhoto(face);
                studio->setChargement(true, "Vue 3D : préparation…");
                etat->setText("IA de ce PC : la forme 3D est calculée à partir de la face et du dos (environ 1 minute 30).");
                generateur->tour3d(dossier3d, face, dos, forcer ? QRandomGenerator::global()->bounded(1, 100000) : 7);
                (*majBoutons)();
                return;
            }
            forcer = false;
            v = face.isNull() ? Essayage::Vue::Face : Essayage::Vue::Dos;   // d'abord les photos qui manquent
        }
        // « Refaire » sans article : un autre mannequin pour ce corps
        if (forcer && l.isEmpty())
            Essayage::changerMannequin(*corps, v);
        const QString cle = Essayage::cle(*corps, l, v);
        *cleActuelle = cle;
        const QImage enCache = forcer ? QImage() : Essayage::lireCache(cle);
        if (!enCache.isNull()) {
            generateur->annuler();
            attente->stop();
            studio->setChargement(false);
            studio->setPhoto(enCache);
            etat->setObjectName(Essayage::estValidee(cle) ? "etatValide" : "etat");
            etat->setText(Essayage::estValidee(cle) ? "Photo validée, enregistrée dans images_marketing."
                                                     : "Photo déjà générée. Vérifiez-la puis validez.");
            repolir(etat);
            (*majBoutons)();
            return;
        }
        studio->setChargement(true, l.isEmpty() ? "Génération du corps…" : "Habillage en cours…");
        etat->setObjectName("etat");
        if (MoteurLocal::disponible())
            etat->setText(l.isEmpty() ? QString("IA de ce PC : quelques secondes.")
                                      : QString("IA de ce PC : environ 1 minute par article, sans quota ni Internet."));
        else
            etat->setText(l.size() > 1 ? QString("IA gratuite : un article après l'autre (environ 30 secondes chacun, "
                                                 "plus si la file d'attente est longue).")
                                       : QString("IA gratuite : environ 20 à 40 secondes (plus si la file d'attente est longue)."));
        repolir(etat);
        // références : photo de chaque article, dans la couleur essayée (IA « autres couleurs »)
        QList<QImage> refs;
        QList<Essayage::Zone> zones;   // zone de chaque photo (haut, bas, robe...) : choix de l'IA
        for (const Essayage::Piece &pc : l) {
            QImage img = photoDe(pc.produit);
            const bool autreCouleur = !pc.couleurCode.isEmpty()
                                      && pc.couleurCode.compare(pc.produit.couleurCode(), Qt::CaseInsensitive) != 0;
            if (!img.isNull() && autreCouleur)
                img = Produit::recolorer(Produit::preparerPhoto(img, 900), QColor(pc.couleurCode));
            if (!img.isNull()) {
                refs << img;
                zones << pc.zone;
            }
        }
        QStringList etapes;   // une clé par étape (articles 1, 1+2, 1+2+3...) : rien n'est refait deux fois
        for (int i = 1; i <= l.size(); ++i)
            etapes << Essayage::cle(*corps, l.mid(0, i), v) + QString("_e%1").arg(i);
        const Essayage::Morphologie m = *corps;
        QObject::disconnect(attente, nullptr, nullptr, nullptr);
        QObject::connect(attente, &QTimer::timeout, dlg,
                         [=] { generateur->generer(cle, refs, zones, m, v, etapes, forcer); });
        attente->start();
        (*majBoutons)();
    };

    QObject::connect(generateur, &GenerateurEssayage::termine, dlg, [=](const QString &cle, const QImage &img) {
        Essayage::ecrireCache(cle, img);
        if (cle != *cleActuelle)
            return;   // la tenue a changé entre-temps
        if (enTrois()) {   // photo de face ou de dos prête : suite de la vue 3D
            studio->setPhoto(img);
            QTimer::singleShot(0, dlg, [=] { (*demanderPhoto)(false); });
            return;
        }
        studio->setChargement(false);
        studio->setPhoto(img);
        etat->setObjectName("etat");
        etat->setText("Vérifiez la photo : « Valider » si l'article est fidèle, sinon « Refaire ».");
        repolir(etat);
        (*majBoutons)();
    });
    QObject::connect(generateur, &GenerateurEssayage::tourPret, dlg, [=](const QString &dossier) {
        if (dossier == *cleActuelle && enTrois())
            (*demanderPhoto)(false);
    });
    QObject::connect(generateur, &GenerateurEssayage::progression, dlg, [=](const QString &cle, int fait, int total) {
        if (cle == *cleActuelle)
            studio->setChargement(true, QString("Habillage : article %1 sur %2…").arg(fait + 1).arg(total));
    });
    QObject::connect(generateur, &GenerateurEssayage::avancement, dlg, [=](const QString &cle, const QString &texte) {
        if (cle == *cleActuelle)
            studio->setChargement(true, texte);
    });
    QObject::connect(generateur, &GenerateurEssayage::echec, dlg, [=](const QString &cle, const QString &message) {
        if (cle != *cleActuelle)
            return;
        studio->setChargement(false);
        studio->setMessage(message);   // l'explication complète au milieu du cadre, jamais par-dessus la photo
        etat->setObjectName("dispoNon");
        etat->setText("La photo n'a pas pu être faite.");
        repolir(etat);
        (*majBoutons)();
    });

    *majTenue = [=]() {
        while (QLayoutItem *it = listeTenue->takeAt(0)) {
            if (it->widget()) it->widget()->deleteLater();
            delete it;
        }
        double total = 0;
        if (tenue->isEmpty()) {
            auto *vide = new QLabel("Aucun article. Cliquez sur un article de la collection pour l'essayer.");
            vide->setObjectName("note");
            vide->setWordWrap(true);
            styler(vide);
            listeTenue->addWidget(vide);
        }
        for (int couche : {3, 2, 1, 0}) {
            if (!tenue->contains(couche))
                continue;
            const Essayage::Piece pc = tenue->value(couche);
            const Produit &p = pc.produit;
            auto *cadre = new QFrame;
            cadre->setObjectName("pieceTenue");
            cadre->setProperty("choisie", couche == *choisie);
            auto *g = new QGridLayout(cadre);
            g->setContentsMargins(10, 10, 10, 10);
            g->setHorizontalSpacing(10);
            g->setVerticalSpacing(4);
            auto *selection = new QPushButton;
            selection->setFlat(true);
            selection->setFixedSize(60, 72);
            selection->setIconSize(QSize(60, 72));
            selection->setIcon(QIcon(miniature(photoDe(p), 60, 72)));
            selection->setStyleSheet("QPushButton{border:none;background:transparent;}");
            selection->setCursor(Qt::PointingHandCursor);
            selection->setToolTip("Choisir cet article pour le devis ou la fiche");
            g->addWidget(selection, 0, 0, 4, 1, Qt::AlignTop);
            auto *nom = new QLabel(QString("<b>%1</b>").arg(p.nom().toHtmlEscaped()));
            nom->setObjectName("texte");
            g->addWidget(nom, 0, 1);
            const Essayage::Taille t = Essayage::tailleDe(*corps, pc);
            auto *zone = new QLabel(QString("%1 · taille %2").arg(Essayage::nomZone(pc.zone), t.libelle));
            zone->setObjectName("discret");
            g->addWidget(zone, 1, 1);
            auto *pastilles = new QHBoxLayout;
            pastilles->setSpacing(4);
            for (const Produit::Couleur &c : p.couleursDisponibles()) {
                auto *b = new QPushButton;
                b->setObjectName("pastille");
                b->setCheckable(true);
                b->setChecked(c.second.compare(pc.couleurCode, Qt::CaseInsensitive) == 0);
                b->setCursor(Qt::PointingHandCursor);
                b->setToolTip(c.first);
                b->setStyleSheet(QString("QPushButton#pastille{background:%1;}").arg(c.second));
                QObject::connect(b, &QPushButton::clicked, cadre, [=] { (*ajouter)(p, c.second); });
                pastilles->addWidget(b);
            }
            pastilles->addStretch();
            g->addLayout(pastilles, 2, 1);
            const int pieces = Essayage::piecesDeLaTaille(p, pc.couleurCode, t.lettre);
            const Produit::StockCouleur st = p.stockCouleur(pc.couleurCode);
            QString dispo = pieces > 0 ? QString("%1 : %2 pièce(s) par paquet").arg(t.lettre).arg(pieces)
                                       : QString("%1 absente du paquet").arg(t.lettre);
            dispo += st.paquets > 0 ? QString(" · %1 paquet(s)").arg(st.paquets) : QString(" · rupture");
            auto *lDispo = new QLabel(dispo);
            lDispo->setObjectName(pieces > 0 && st.paquets > 0 ? "dispoOk" : "dispoNon");
            lDispo->setWordWrap(true);
            g->addWidget(lDispo, 3, 1);
            auto *retirer = new QPushButton("Retirer");
            retirer->setObjectName("lien");
            retirer->setCursor(Qt::PointingHandCursor);
            g->addWidget(retirer, 0, 2, Qt::AlignTop | Qt::AlignRight);
            g->setColumnStretch(1, 1);
            QObject::connect(retirer, &QPushButton::clicked, cadre, [=] {
                tenue->remove(couche);
                if (*choisie == couche)
                    *choisie = tenue->isEmpty() ? -1 : tenue->firstKey();
                (*majTenue)();
                (*majCollection)();
                (*demanderPhoto)(false);
            });
            QObject::connect(selection, &QPushButton::clicked, cadre, [=] {
                *choisie = couche;
                (*majTenue)();
            });
            styler(cadre);
            listeTenue->addWidget(cadre);
            total += st.prixPaquet();
        }
        infoTenue->setText(QString("%1 article(s)").arg(tenue->size()));
        totalTenue->setText(tenue->isEmpty() ? QString()
                                             : QString("Paquets : %1 DT").arg(QLocale(QLocale::French).toString(double(total), 'f', 3)));
        corpsResume->setText(QString("%1 · hauts %2 · pantalons %3 · poitrine %4, taille %5, hanches %6 cm")
                                 .arg(corps->genre, corps->haut.libelle, corps->bas.libelle)
                                 .arg(qRound(corps->poitrine())).arg(qRound(corps->tourTaille()))
                                 .arg(qRound(corps->hanches())));
        (*majBoutons)();
    };

    *ajouter = [=](const Produit &p, const QString &code) {
        const Essayage::Zone zone = Essayage::zoneDe(p);
        const int couche = coucheDe(zone);
        if (couche == 2) {             // une robe remplace le haut et le bas
            tenue->remove(0);
            tenue->remove(1);
        } else if (couche == 0 || couche == 1) {
            tenue->remove(2);
        }
        const QString couleur = code.isEmpty() ? p.couleurCode() : code;
        tenue->insert(couche, {p, couleur, p.nomDeCouleur(couleur), zone});
        *choisie = couche;
        (*majTenue)();
        (*majCollection)();
        (*demanderPhoto)(false);
    };

    auto construireCollection = [=]() {
        for (const Produit &p : collection) {
            auto *ligne = new QPushButton;
            ligne->setObjectName("ligneCollection");
            ligne->setCursor(Qt::PointingHandCursor);
            ligne->setMinimumHeight(80);
            auto *g = new QHBoxLayout(ligne);
            g->setContentsMargins(8, 8, 10, 8);
            g->setSpacing(10);
            auto *vign = new QLabel;
            vign->setPixmap(miniature(photoDe(p), 56, 64));
            vign->setAttribute(Qt::WA_TransparentForMouseEvents);
            g->addWidget(vign);
            auto *texte = new QLabel(QString("<div style='color:#0B4F55;font-size:13px;font-weight:bold;'>%1</div>"
                                             "<div style='color:#6D8A8E;font-size:11px;'>%2 · %3</div>"
                                             "<div style='color:%4;font-size:11px;'>%5</div>")
                                         .arg(p.nom().toHtmlEscaped(), p.categorie().toHtmlEscaped(), p.genre(),
                                              p.stockPaquets() > 0 ? "#5F8589" : "#C0392B",
                                              p.stockPaquets() > 0 ? QString("%1 paquet(s) en stock").arg(p.stockPaquets())
                                                                   : QString("Rupture de stock")));
            texte->setTextFormat(Qt::RichText);
            texte->setAttribute(Qt::WA_TransparentForMouseEvents);
            g->addWidget(texte, 1);
            const Produit copie = p;
            QObject::connect(ligne, &QPushButton::clicked, ligne, [=] { (*ajouter)(copie, QString()); });
            styler(ligne);
            liste->addWidget(ligne);
            lignes->append({ligne, p});
        }
        liste->addStretch();
    };

    *majCollection = [=]() {
        const QString cherche = sansAccents(recherche->text().trimmed());
        const int f = groupeFiltres->checkedId();
        int n = 0;
        for (const auto &l : *lignes) {
            const Produit &p = l.second;
            const Essayage::Zone z = Essayage::zoneDe(p);
            bool ok = Essayage::convientA(p, corps->genre);
            if (ok && f == 1) ok = z == Essayage::Zone::Haut;
            if (ok && f == 2) ok = Essayage::zoneBas(z);
            if (ok && f == 3) ok = coucheDe(z) == 2;
            if (ok && f == 4) ok = z == Essayage::Zone::Dessus;
            if (ok && !cherche.isEmpty())
                ok = sansAccents(p.nom() + " " + p.categorie() + " " + p.matiere() + " " + p.couleur()).contains(cherche);
            l.first->setVisible(ok);
            bool porte = false;
            for (const Essayage::Piece &x : *tenue)
                porte = porte || x.produit.id() == p.id();
            l.first->setProperty("porte", porte);
            repolir(l.first);
            n += ok;
        }
        infoCollection->setText(QString("%1 article(s) · %2").arg(n).arg(corps->genre));
    };

    QObject::connect(recherche, &QLineEdit::textChanged, dlg, [=] { (*majCollection)(); });
    QObject::connect(groupeFiltres, &QButtonGroup::idClicked, dlg, [=] { (*majCollection)(); });
    QObject::connect(groupeVues, &QButtonGroup::idClicked, dlg, [=] { (*demanderPhoto)(false); });
    studio->quandGlisse = [=](int sens) {
        const int v = (groupeVues->checkedId() + sens + 3) % 3;
        groupeVues->button(v)->setChecked(true);
        (*demanderPhoto)(false);
    };

    // ---------- Navigation et actions ----------
    QObject::connect(btnContinuer, &QPushButton::clicked, dlg, [=] {
        *corps = lireCorps();
        g_genre = corps->genre;
        g_haut = corps->haut.libelle;
        g_bas = *basTouche ? corps->bas.libelle : QString();
        // une pièce qui ne convient plus au genre choisi est retirée
        for (int c : tenue->keys())
            if (!Essayage::convientA(tenue->value(c).produit, corps->genre))
                tenue->remove(c);
        pile->setCurrentIndex(1);
        (*majCollection)();
        (*majTenue)();
        (*demanderPhoto)(false);
    });
    QObject::connect(btnCorps, &QPushButton::clicked, dlg, [=] {
        generateur->annuler();
        attente->stop();
        studio->setChargement(false);
        pile->setCurrentIndex(0);
        (*majBoutons)();
    });
    QObject::connect(btnRetirer, &QPushButton::clicked, dlg, [=] {
        tenue->clear();
        *choisie = -1;
        (*majTenue)();
        (*majCollection)();
        (*demanderPhoto)(false);
    });
    QObject::connect(btnCle, &QPushButton::clicked, dlg, [=] {
        reglerIa(dlg);
        if (pile->currentIndex() == 1)
            (*demanderPhoto)(false);
        (*majBoutons)();
    });
    QObject::connect(btnRefaire, &QPushButton::clicked, dlg, [=] { (*demanderPhoto)(true); });
    QObject::connect(btnValider, &QPushButton::clicked, dlg, [=] {
        QStringList noms = {corps->genre, corps->haut.libelle};
        for (const Essayage::Piece &pc : listeTenueOrdonnee())
            noms << pc.produit.nom() << pc.couleurNom;
        const QString chemin = Essayage::enregistrerValidee(*cleActuelle, studio->photo(), noms.join('_'));
        etat->setObjectName(chemin.isEmpty() ? "dispoNon" : "etatValide");
        etat->setText(chemin.isEmpty() ? QString("Impossible d'enregistrer la photo.")
                                       : "Photo validée, enregistrée dans images_marketing.");
        repolir(etat);
        (*majBoutons)();
    });
    QObject::connect(btnPleinEcran, &QPushButton::clicked, dlg, [=] { studio->quandDoubleClic(); });
    studio->quandDoubleClic = [=] {
        if (studio->enTour())
            pleinEcranTour(dlg, studio->dossierTour(), studio->angle());
        else
            pleinEcran(dlg, studio->photo());
    };
    QObject::connect(btnExporter, &QPushButton::clicked, dlg, [=] {
        const QString f = QFileDialog::getSaveFileName(dlg, "Exporter la photo", "essayage.png", "Image PNG (*.png)");
        if (!f.isEmpty())
            studio->photo().save(f);
    });
    QObject::connect(btnFermer, &QPushButton::clicked, dlg, &QDialog::reject);
    QObject::connect(btnFiche, &QPushButton::clicked, dlg, [&, tenue, choisie] {
        if (!tenue->contains(*choisie)) return;
        resultat = {Resultat::Fiche, tenue->value(*choisie).produit.id(), tenue->value(*choisie).couleurCode};
        fenetre.accept();
    });
    QObject::connect(btnDevis, &QPushButton::clicked, dlg, [&, tenue, choisie] {
        if (!tenue->contains(*choisie)) return;
        resultat = {Resultat::Devis, tenue->value(*choisie).produit.id(), tenue->value(*choisie).couleurCode};
        fenetre.accept();
    });

    // ---------- Départ ----------
    construireTailles(false);
    construireCollection();
    if (depart.id()) {   // ouvert depuis la fiche : cet article dans la tenue
        const Essayage::Zone z = Essayage::zoneDe(depart);
        const QString code = couleurCode.isEmpty() ? depart.couleurCode() : couleurCode;
        tenue->insert(coucheDe(z), {depart, code, depart.nomDeCouleur(code), z});
        *choisie = coucheDe(z);
    }
    styler(page);
    (*majBoutons)();
    if (!erreur.isEmpty())
        intro->setText("Impossible de lire la collection : " + erreur.toHtmlEscaped());

    fenetre.exec();
    generateur->annuler();
    return resultat;
}

} // namespace EssayageUi
