// =============================================================================
//  MODULE VISAGE (Face ID) - partie MÉTIER : Oracle + OpenCV
// =============================================================================
#include "visage.h"
#include "chemin_modeles.h"   // généré par qmake : DOSSIER_MODELES = dossier visage/modeles du projet

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QVariant>
#include <cmath>

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/objdetect/face.hpp>

// ---------------------------------------------------------------------------
//  ORACLE : colonne EMPLOYE.VISAGE (128 nombres séparés par des « ; »)
// ---------------------------------------------------------------------------
void Visage::preparerBase()
{
    static bool fait = false;
    if (fait) return;
    fait = true;
    QSqlQuery test;
    if (test.exec("SELECT VISAGE FROM EMPLOYE WHERE 1 = 0")) return;
    QSqlQuery alter;
    if (!alter.exec("ALTER TABLE EMPLOYE ADD (VISAGE VARCHAR2(4000))"))
        qWarning("EMPLOYE.VISAGE : %s", qPrintable(alter.lastError().text()));
}

QString Visage::versTexte(const QVector<float> &empreinte)
{
    QStringList l;
    for (float v : empreinte) l << QString::number(double(v), 'f', 5);
    return l.join(';');
}

QVector<float> Visage::depuisTexte(const QString &texte)
{
    QVector<float> v;
    for (const QString &s : texte.split(';', Qt::SkipEmptyParts)) v << s.toFloat();
    return v;
}

bool Visage::enregistrer(int idEmploye, const QVector<float> &empreinte)
{
    preparerBase();
    if (dejaUtilisePar(empreinte, idEmploye).id > 0) return false;   // jamais le même visage sur deux comptes
    QSqlQuery q;
    q.prepare("UPDATE EMPLOYE SET VISAGE = ? WHERE ID_EMPLOYE = ?");
    q.addBindValue(versTexte(empreinte));
    q.addBindValue(idEmploye);
    return q.exec() && q.numRowsAffected() > 0;
}

bool Visage::effacer(int idEmploye)
{
    preparerBase();
    QSqlQuery q;
    q.prepare("UPDATE EMPLOYE SET VISAGE = NULL WHERE ID_EMPLOYE = ?");
    q.addBindValue(idEmploye);
    return q.exec();
}

bool Visage::aUnVisage(int idEmploye)
{
    preparerBase();
    QSqlQuery q;
    q.prepare("SELECT COUNT(*) FROM EMPLOYE WHERE ID_EMPLOYE = ? AND VISAGE IS NOT NULL");
    q.addBindValue(idEmploye);
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}

QList<EmpreinteEmploye> Visage::empreintes()
{
    preparerBase();
    QList<EmpreinteEmploye> liste;
    QSqlQuery q;
    if (!q.exec("SELECT ID_EMPLOYE, LOGIN, PRENOM || ' ' || NOM, VISAGE FROM EMPLOYE WHERE VISAGE IS NOT NULL"))
        return liste;
    while (q.next()) {
        EmpreinteEmploye e;
        e.id = q.value(0).toInt();
        e.login = q.value(1).toString();
        e.nom = q.value(2).toString().trimmed();
        e.empreinte = depuisTexte(q.value(3).toString());
        if (!e.empreinte.isEmpty()) liste << e;
    }
    return liste;
}

// Page « Gérer les Face ID » : tous les employés qui ont un visage enregistré
QList<InfoVisage> Visage::liste()
{
    preparerBase();
    QList<InfoVisage> liste;
    QSqlQuery q;
    q.prepare("SELECT ID_EMPLOYE, LOGIN, TRIM(PRENOM || ' ' || NOM), POSTE FROM EMPLOYE "
              "WHERE VISAGE IS NOT NULL ORDER BY UPPER(NOM), UPPER(PRENOM)");
    if (!q.exec()) {
        qWarning("Visage::liste : %s", qPrintable(q.lastError().text()));
        return liste;
    }
    while (q.next()) {
        InfoVisage e;
        e.id = q.value(0).toInt();
        e.login = q.value(1).toString().trimmed();
        e.nom = q.value(2).toString().trimmed();
        e.poste = q.value(3).toString().trimmed();
        if (e.nom.isEmpty()) e.nom = e.login;
        liste << e;
    }
    return liste;
}

// Administrateur = poste « Administrateur » (liste des postes du module Employés) ou compte admin
bool Visage::estAdministrateur(int idEmploye)
{
    QSqlQuery q;
    q.prepare("SELECT COUNT(*) FROM EMPLOYE WHERE ID_EMPLOYE = ? "
              "AND (UPPER(TRIM(POSTE)) IN ('ADMINISTRATEUR', 'ADMIN') OR UPPER(LOGIN) IN ('ADMIN', 'ADMINN'))");
    q.addBindValue(idEmploye);
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}

EmpreinteEmploye Visage::dejaUtilisePar(const QVector<float> &empreinte, int idEmploye)
{
    return dejaUtilisePar(empreinte, idEmploye, empreintes());
}

EmpreinteEmploye Visage::dejaUtilisePar(const QVector<float> &empreinte, int idEmploye, const QList<EmpreinteEmploye> &parmi)
{
    EmpreinteEmploye trouve;
    double meilleur = SEUIL;
    for (const EmpreinteEmploye &e : parmi) {
        if (e.id == idEmploye) continue;
        const double r = ressemblance(empreinte, e.empreinte);
        if (r >= meilleur) { meilleur = r; trouve = e; }
    }
    return trouve;
}

double Visage::ressemblance(const QVector<float> &a, const QVector<float> &b)
{
    if (a.isEmpty() || a.size() != b.size()) return 0;
    double ab = 0, aa = 0, bb = 0;
    for (int i = 0; i < a.size(); ++i) {
        ab += double(a[i]) * b[i];
        aa += double(a[i]) * a[i];
        bb += double(b[i]) * b[i];
    }
    return (aa > 0 && bb > 0) ? ab / std::sqrt(aa * bb) : 0;
}

// ---------------------------------------------------------------------------
//  OPENCV : YuNet (trouve les visages) + SFace (empreinte d'un visage)
// ---------------------------------------------------------------------------
struct MoteurVisage::Interne
{
    cv::Ptr<cv::FaceDetectorYN> detecteur;
    cv::Ptr<cv::FaceRecognizerSF> reconnaisseur;
    QString erreur;
};

namespace {
// Les modèles sont cherchés à côté du programme (dossier modeles/), puis dans le dossier du projet
QString cheminModele(const QString &fichier)
{
    const QStringList dossiers = {QCoreApplication::applicationDirPath() + "/modeles",
                                  QCoreApplication::applicationDirPath() + "/../modeles",
                                  QString::fromUtf8(DOSSIER_MODELES)};
    for (const QString &d : dossiers) {
        const QString c = QDir(d).filePath(fichier);
        if (QFile::exists(c)) return QDir::toNativeSeparators(c);
    }
    return QString();
}
}

MoteurVisage::MoteurVisage() : d(new Interne)
{
    const QString yunet = cheminModele("face_detection_yunet_2023mar.onnx");
    const QString sface = cheminModele("face_recognition_sface_2021dec.onnx");
    if (yunet.isEmpty() || sface.isEmpty()) {
        d->erreur = "Modèles du visage introuvables (dossier visage/modeles).";
        return;
    }
    try {
        // seuil de confiance 0,8 ; on garde les 5 meilleurs visages
        d->detecteur = cv::FaceDetectorYN::create(yunet.toLocal8Bit().toStdString(), "", cv::Size(320, 320),
                                                  0.8f, 0.3f, 5);
        d->reconnaisseur = cv::FaceRecognizerSF::create(sface.toLocal8Bit().toStdString(), "");
    } catch (const cv::Exception &e) {
        d->erreur = QString("OpenCV : %1").arg(QString::fromStdString(e.what()));
        d->detecteur.release();
        d->reconnaisseur.release();
    }
}

MoteurVisage::~MoteurVisage() = default;

MoteurVisage &MoteurVisage::instance()
{
    static MoteurVisage moteur;
    return moteur;
}

bool MoteurVisage::pret() const { return d->detecteur && d->reconnaisseur; }
QString MoteurVisage::erreur() const { return d->erreur; }

bool MoteurVisage::analyser(const QImage &image, int *nbVisages, QRectF *cadre, QVector<float> *empreinte)
{
    if (nbVisages) *nbVisages = 0;
    if (!pret() || image.isNull()) return false;

    // QImage -> cv::Mat (BGR), réduite à 640 px de large au plus (plus rapide)
    QImage rgb = image.convertToFormat(QImage::Format_RGB888);
    const double echelle = rgb.width() > 640 ? 640.0 / rgb.width() : 1.0;
    if (echelle < 1.0) rgb = rgb.scaledToWidth(640, Qt::SmoothTransformation);
    cv::Mat vue(rgb.height(), rgb.width(), CV_8UC3, const_cast<uchar *>(rgb.constBits()), size_t(rgb.bytesPerLine()));
    cv::Mat bgr;
    cv::cvtColor(vue, bgr, cv::COLOR_RGB2BGR);

    try {
        d->detecteur->setInputSize(bgr.size());
        cv::Mat visages;
        d->detecteur->detect(bgr, visages);
        if (visages.empty() || visages.rows == 0) return false;
        if (nbVisages) *nbVisages = visages.rows;

        // le plus grand visage (le plus proche de la caméra)
        int meilleur = 0;
        float aire = 0;
        for (int i = 0; i < visages.rows; ++i) {
            const float a = visages.at<float>(i, 2) * visages.at<float>(i, 3);
            if (a > aire) { aire = a; meilleur = i; }
        }
        if (cadre)
            *cadre = QRectF(visages.at<float>(meilleur, 0) / echelle, visages.at<float>(meilleur, 1) / echelle,
                            visages.at<float>(meilleur, 2) / echelle, visages.at<float>(meilleur, 3) / echelle);
        if (empreinte) {
            cv::Mat aligne, vecteur;
            d->reconnaisseur->alignCrop(bgr, visages.row(meilleur), aligne);
            d->reconnaisseur->feature(aligne, vecteur);
            const cv::Mat v = vecteur.reshape(1, 1);
            empreinte->resize(v.cols);
            for (int i = 0; i < v.cols; ++i) (*empreinte)[i] = v.at<float>(0, i);
        }
        return true;
    } catch (const cv::Exception &e) {
        d->erreur = QString("OpenCV : %1").arg(QString::fromStdString(e.what()));
        return false;
    }
}
