#ifndef CARTEGPS_H
#define CARTEGPS_H

// =============================================================================
//  MODULE FOURNISSEURS - partie GRAPHIQUE : carte GPS (OpenStreetMap)
//  Les tuiles de la carte sont téléchargées sur tile.openstreetmap.org (gardées en cache sur le disque).
//   - glisser : déplacer la carte ; molette ou boutons + / - : zoom
//   - en mode « choisir » : un clic pose l'épingle -> positionChoisie(lat, lon)
//   - chercherAdresse() : trouve une adresse (Nominatim) et y pose l'épingle
//   - l'adresse du point cliqué est retrouvée toute seule -> adresseTrouvee(texte)
//   - brancherSuggestions() : adresses proposées pendant la frappe (service gratuit Photon, en Tunisie)
// =============================================================================

#include <QHash>
#include <QPixmap>
#include <QPointF>
#include <QSet>
#include <QStringList>
#include <QWidget>

class QNetworkAccessManager;
class QNetworkReply;
class QToolButton;
class QLineEdit;
class QCompleter;
class QStandardItemModel;

class CarteGps : public QWidget
{
    Q_OBJECT

public:
    explicit CarteGps(QWidget *parent = nullptr);

    void setChoixPossible(bool oui) { m_choix = oui; setCursor(oui ? Qt::CrossCursor : Qt::OpenHandCursor); }
    void setPosition(double lat, double lon, bool centrer = true);   // pose l'épingle
    void effacerPosition();
    bool aPosition() const { return m_aPosition; }
    double latitude() const { return m_lat; }
    double longitude() const { return m_lon; }
    void centrerSur(double lat, double lon, int zoom);
    void chercherAdresse(const QString &adresse);   // adresse en Tunisie, coordonnées ou lien Google Maps
    void retrouverAdresse(double lat, double lon);   // -> adresseTrouvee + lieuTrouve
    static bool lirePosition(const QString &texte, double &lat, double &lon);
    // Suggestions d'adresses en Tunisie pendant la frappe (liste sous le champ, comme un navigateur) :
    // choisir une suggestion pose l'épingle.
    void brancherSuggestions(QLineEdit *champ);

    static QString lienItineraire(double lat, double lon);   // Google Maps : itinéraire jusqu'au point
    static QString lienRecherche(const QString &adresse);    // Google Maps : cherche l'adresse écrite (Tunisie)
    static QString lienCarte(double lat, double lon);         // Google Maps : le point sur la carte

signals:
    void positionChoisie(double lat, double lon);
    void adresseTrouvee(const QString &adresse);
    // ville, délégation, gouvernorat... du point (lieux) ; commune : le nom à mettre dans « Ville »
    void lieuTrouve(double lat, double lon, const QStringList &lieux, const QString &commune);
    void rechercheEchouee(const QString &message);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void resizeEvent(QResizeEvent *) override;

private:
    void chercherNominatim(const QString &adresse, int essai);
    QPointF versMonde(double lat, double lon) const;   // pixels du monde au zoom actuel
    void versGeo(const QPointF &monde, double &lat, double &lon) const;
    void zoomer(int delta, const QPointF &autour);
    void demanderTuile(int x, int y, int z);

    QNetworkAccessManager *m_reseau;
    QHash<QString, QPixmap> m_tuiles;
    QSet<QString> m_enCours;
    int m_zoom = 12;
    QPointF m_centre;              // centre de la vue, en pixels du monde
    bool m_aPosition = false;
    double m_lat = 0, m_lon = 0;
    bool m_choix = false;
    QPoint m_appui, m_dernier;
    bool m_glisse = false;
    QToolButton *m_plus, *m_moins;
    QNetworkReply *m_suggestionEnCours = nullptr;
};

#endif // CARTEGPS_H
