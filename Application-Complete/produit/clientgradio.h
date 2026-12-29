#ifndef CLIENTGRADIO_H
#define CLIENTGRADIO_H

// =============================================================================
//  MODULE PRODUIT - ESSAYAGE VIRTUEL : appel des IA GRATUITES de Hugging Face
//
//  Les IA d'essayage open source (FASHN VTON 1.5, IDM-VTON, OOTDiffusion) et l'IA qui crée le
//  mannequin (FLUX.1 schnell) tournent gratuitement sur Hugging Face Spaces. Chaque Space est une
//  application « Gradio » qui s'appelle par HTTPS, sans bibliothèque à installer :
//    1) POST {hote}{prefixe}/upload          : envoi des photos (mannequin, article) -> chemins sur le serveur
//    2) POST {hote}{prefixe}/call/{fonction} : lancement du calcul -> numéro de la demande (event_id)
//    3) GET  {hote}{prefixe}/call/{fonction}/{event_id} : attente du résultat (flux « event: complete »)
//    4) GET  l'URL de la photo produite (souvent au format WebP, lu par lireImage)
//  Le préfixe vaut "/gradio_api" (Gradio 5 et 6) ou "" (Gradio 4) : il est lu dans {hote}/config.
//
//  Quota : sans compte, Hugging Face n'autorise que quelques photos par jour et par connexion.
//  Avec un compte gratuit (jeton « Read »), environ 5 minutes de calcul par jour (10 à 15 photos).
// =============================================================================

#include <QHash>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>

#include <functional>

class QNetworkAccessManager;
class QNetworkReply;
class QNetworkRequest;

class ClientGradio : public QObject
{
public:
    explicit ClientGradio(QNetworkAccessManager *reseau, QObject *parent = nullptr);

    // Jeton Hugging Face (facultatif) : plus de quota gratuit par jour
    void setJeton(const QString &jeton) { m_jeton = jeton.trimmed(); }

    // Appelle la fonction « fonction » du Space « hote » (ex. https://fashn-ai-fashn-vton-1-5.hf.space).
    // Dans « donnees », un objet {"__image": n} est remplacé par la n-ième photo de « images » (envoyée avant).
    // « fin » reçoit la première photo du résultat, ou un message d'erreur (photo nulle).
    using Fin = std::function<void(const QImage &image, const QString &erreur)>;
    void appeler(const QString &hote, const QString &fonction, const QJsonArray &donnees,
                 const QList<QImage> &images, Fin fin);
    void annuler();   // la réponse d'une demande annulée est ignorée
    bool enCours() const { return !m_reponse.isNull(); }

    // Lit une photo (PNG, JPEG... et WebP, même sans le module « Qt Image Formats »)
    static QImage lireImage(const QByteArray &donnees);
    static QJsonObject image(int numero) { return QJsonObject{{"__image", numero}}; }

private:
    QNetworkRequest requete(const QString &url) const;
    void suivre(QNetworkReply *r, std::function<void(QNetworkReply *)> suite);
    void etapePrefixe(int tour, const QString &hote, const QString &fonction, const QJsonArray &donnees,
                      const QList<QImage> &images, Fin fin);
    void etapeEnvoi(int tour, const QString &base, const QString &fonction, const QJsonArray &donnees,
                    const QList<QImage> &images, QStringList chemins, Fin fin);
    void etapeCalcul(int tour, const QString &base, const QString &fonction, const QJsonArray &donnees, Fin fin);

    QNetworkAccessManager *m_reseau;
    QPointer<QNetworkReply> m_reponse;
    QString m_jeton;
    QHash<QString, QString> m_prefixes;   // hôte -> préfixe de l'API (lu une fois)
    int m_tour = 0;
};

#endif // CLIENTGRADIO_H
