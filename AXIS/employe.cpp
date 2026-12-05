#include "employe.h"
#include "connexion.h"
#include "axis.h"
#include "ui_axis.h"
#include "charts.h"
#include <QtWidgets>
#include <QTimer>
#include <QLocale>
#include <QPainter>
#include <QLabel>
#include <QPushButton>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>
#include <QRegularExpression>
#include <QFile>
#include <QDate>
#include <QPair>
#include <QCryptographicHash>
#include <QList>
#include <QSettings>
#include <QVariantAnimation>
#include <QPropertyAnimation>
#include <QGraphicsOpacityEffect>
#include <QGraphicsDropShadowEffect>
#include <QPointer>
#include <QEvent>
#include <QKeyEvent>

// Table Oracle EMPLOYE (SQL Developer, connexion « axis »).
// Ordre des colonnes = ordre lu par depuis().
static const char *kCols =
    "ID_EMPLOYE,NOM,PRENOM,TELEPHONE,EMAIL,GRADE,DISPONIBILITE,AGE,"
    "HEURES_TRAVAIL_SEMAINE,JOURS_CONGE_RESTANTS,POSTE";

// Dernière erreur (les erreurs d'un QSqlQuery ne remontent pas toujours dans QSqlDatabase)
static QString s_erreur;

// Traduit les erreurs Oracle les plus fréquentes en message compréhensible
static QString messageSql(const QSqlQuery &q)
{
    const QString t = q.lastError().text();
    if (t.contains("ORA-02292"))
        return "cet employé est utilisé ailleurs (par exemple affecté à une garde).";
    if (t.contains("ORA-00001"))
        return "cette valeur existe déjà (email ou identifiant).";
    if (t.contains("ORA-02290"))
        return "une valeur est refusée par une contrainte de la base (grade, poste, âge, heures, congés ou disponibilité).";
    if (t.contains("ORA-12899"))
        return "une valeur est trop longue pour sa colonne.";
    return t;
}

static bool lancer(QSqlQuery &q)
{
    if (q.exec()) return true;
    s_erreur = messageSql(q);
    return false;
}

static int entier(const QVariant &v) { return qRound(v.toDouble()); }   // NUMBER(5,2) -> int

static Employe depuis(const QSqlQuery &q)
{

    Employe e;

    e.id = q.value(0).toString();
    e.nom = q.value(1).toString();
    e.prenom = q.value(2).toString();
    e.telephone = q.value(3).toString();
    e.email = q.value(4).toString();
    e.grade = q.value(5).toString();

    e.poste = q.value(10).toString();

    e.disponibilite = q.value(6).toString();
    e.age = entier(q.value(7));
    e.heures = entier(q.value(8));
    e.conges = entier(q.value(9));

    return e;

}

QString Employe::derniereErreur() { return s_erreur; }

// Barre latérale du module Employés (implémentée ici comme demandé).
// ------------------------------------------------------------------ Boutons animés (menu principal + barre latérale)
namespace {

QColor melangerCouleurs(const QColor &a, const QColor &b, qreal t)
{
    return QColor::fromRgbF(a.redF()   + (b.redF()   - a.redF())   * t,
                            a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF()  + (b.blueF()  - a.blueF())  * t);
}

// Animation d'un bouton de module du menu principal (sans Q_OBJECT : aucun moc supplémentaire) :
//  - à l'affichage du menu : apparition en fondu, bouton après bouton ;
//  - au survol : remplissage rouge de gauche à droite, bordure plus claire et halo lumineux qui se soulève ;
//  - au clic : teinte plus sombre.
class BoutonMenuAnime : public QObject
{
public:
    // menuPrincipal = true : grand bouton de module du menu (apparition en fondu) ;
    // false : bouton de la barre latérale (« Menu principal », « Quitter »), même animation au survol / au clic
    explicit BoutonMenuAnime(QPushButton *bouton, bool menuPrincipal = true)
        : QObject(bouton), bouton_(bouton), menuPrincipal_(menuPrincipal)
    {
        bouton_->setCursor(Qt::PointingHandCursor);
        if (menuPrincipal_) bouton_->setMinimumHeight(44);
        bouton_->installEventFilter(this);

        survol_ = new QVariantAnimation(this);
        survol_->setDuration(260);
        survol_->setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(survol_, &QVariantAnimation::valueChanged, this,
                         [this](const QVariant &v) { appliquer(v.toReal()); });
        appliquer(0.0);
    }

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override
    {
        if (obj == bouton_) {
            switch (ev->type()) {
            case QEvent::Enter: animerVers(1.0); break;
            case QEvent::Leave: animerVers(0.0); break;
            case QEvent::Show:  if (menuPrincipal_) lancerEntree(); break;
            case QEvent::Hide:  reinitialiser(); break;
            default: break;
            }
        }
        return QObject::eventFilter(obj, ev);
    }

private:
    void animerVers(qreal cible)
    {
        survol_->stop();
        survol_->setStartValue(niveau_);
        survol_->setEndValue(cible);
        survol_->start();
    }

    // Apparition en fondu ; le rang (propriété « rangMenu », défini dans definirUtilisateur) décale chaque bouton
    void lancerEntree()
    {
        const int generation = ++generation_;
        if (entree_) entree_->stop();
        survol_->stop();
        entreeTerminee_ = false;
        niveau_ = 0.0;
        appliquer(0.0);

        auto *opacite = new QGraphicsOpacityEffect(bouton_);
        opacite->setOpacity(0.0);
        bouton_->setGraphicsEffect(opacite);        // remplace (et supprime) l'effet précédent

        auto *anim = new QPropertyAnimation(opacite, "opacity", opacite);
        anim->setDuration(450);
        anim->setStartValue(0.0);
        anim->setEndValue(1.0);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        entree_ = anim;

        QObject::connect(anim, &QPropertyAnimation::finished, this, [this, generation] {
            QTimer::singleShot(0, this, [this, generation] {
                if (generation != generation_) return;
                entreeTerminee_ = true;
                bouton_->setGraphicsEffect(nullptr);
                appliquer(niveau_);                 // survol en cours pendant l'apparition
            });
        });
        const int rang = bouton_->property("rangMenu").toInt();
        QTimer::singleShot(rang * 110, anim, [anim] { anim->start(); });
    }

    void reinitialiser()
    {
        ++generation_;
        if (entree_) entree_->stop();
        survol_->stop();
        niveau_ = 0.0;
        entreeTerminee_ = true;
        bouton_->setGraphicsEffect(nullptr);
        appliquer(0.0);
    }

    // t = 0 : bouton au repos ; t = 1 : bouton survolé
    void appliquer(qreal t)
    {
        niveau_ = t;

        const QString base = menuPrincipal_ ? QStringLiteral("#16181d") : QStringLiteral("#23282D");
        QString fond;
        if (t <= 0.001) {
            fond = menuPrincipal_ ? base : QStringLiteral("transparent");
        } else if (t >= 0.999) {
            fond = QStringLiteral("qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #ff0000, stop:1 #b00000)");
        } else {
            const qreal pos = t * 0.96;
            fond = QStringLiteral("qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #ff0000, stop:%1 #b00000, stop:%2 %3, stop:1 %3)")
                       .arg(QString::number(pos, 'f', 3), QString::number(pos + 0.04, 'f', 3), base);
        }
        const QString bordure = melangerCouleurs(QColor(0xff, 0x00, 0x00), QColor(0xff, 0x6a, 0x6a), t).name();
        const QString texte = melangerCouleurs(menuPrincipal_ ? QColor(0xe8, 0xe8, 0xe8) : QColor(0xe5, 0xe7, 0xeb),
                                               QColor(0xff, 0xff, 0xff), t).name();

        const QString style = menuPrincipal_
                                  ? QStringLiteral(
                                        "QPushButton { border: 2px solid %1; border-radius: 10px; padding: 8px 14px; font-size: 16px; font-weight: 600; color: %2; background: %3; }"
                                        "QPushButton:hover { background: %3; border-color: %1; color: %2; }"
                                        "QPushButton:pressed { background: #7a0000; }").arg(bordure, texte, fond)
                                  : QStringLiteral(
                                        "QPushButton { border: none; border-radius: 7px; text-align: left; padding-left: 12px; font-size: 14px; color: %1; background: %2; }"
                                        "QPushButton:hover { background: %2; color: %1; }"
                                        "QPushButton:pressed { background: #7a0000; }").arg(texte, fond);
        if (bouton_->styleSheet() != style) bouton_->setStyleSheet(style);

        // Halo rouge autour du bouton (seulement une fois l'apparition terminée)
        if (entreeTerminee_) {
            auto *ombre = qobject_cast<QGraphicsDropShadowEffect *>(bouton_->graphicsEffect());
            if (t > 0.001) {
                if (!ombre) {
                    ombre = new QGraphicsDropShadowEffect(bouton_);
                    ombre->setColor(QColor(255, 40, 40, 190));
                    ombre->setOffset(0, 0);
                    bouton_->setGraphicsEffect(ombre);
                }
                ombre->setBlurRadius(34.0 * t);
                ombre->setYOffset(4.0 * t);
            } else if (ombre) {
                bouton_->setGraphicsEffect(nullptr);
            }
        }
    }

    QPushButton *bouton_ = nullptr;
    bool menuPrincipal_ = true;
    QVariantAnimation *survol_ = nullptr;
    QPointer<QPropertyAnimation> entree_;
    qreal niveau_ = 0.0;
    bool entreeTerminee_ = true;
    int generation_ = 0;
};

// Image de fond d'une page : widget transparent aux clics, placé sous tous les autres, qui suit la taille de la page.
// L'image couvre toute la page (rognée si besoin, alignée à gauche pour garder le camion visible),
// avec un léger voile sombre pour que les boutons et textes restent lisibles.
class FondPage : public QWidget
{
public:
    FondPage(QWidget *page, const QPixmap &image) : QWidget(page), image_(image)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setGeometry(page->rect());
        lower();
        page->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override
    {
        if (obj == parentWidget() && ev->type() == QEvent::Resize) {
            setGeometry(parentWidget()->rect());
            lower();
        }
        return QWidget::eventFilter(obj, ev);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QSize taille = image_.size().scaled(size(), Qt::KeepAspectRatioByExpanding);
        QRect cible(QPoint(0, 0), taille);
        cible.moveTop((height() - taille.height()) / 2);
        p.drawPixmap(cible, image_);
        p.fillRect(rect(), QColor(0, 0, 0, 60));
    }

private:
    QPixmap image_;
};

} // namespace

void animerBoutonSidebar(QPushButton *bouton)
{
    if (bouton) new BoutonMenuAnime(bouton, false);
}

void installerFondPage(QWidget *page, const QString &ressource)
{
    const QPixmap image(ressource);
    if (!page || image.isNull()) return;
    new FondPage(page, image);
}

SidebarFrame::SidebarFrame(QWidget *parent) : QFrame(parent)
{
    setObjectName(QStringLiteral("sidebarFrame"));
    setFixedWidth(200);
    setStyleSheet(QStringLiteral("QFrame#sidebarFrame { background-color: #23282D; border: none; }"));

    auto *logo = new QLabel(QStringLiteral("A.X.I.S"), this);
    logo->setGeometry(22, 22, 150, 32);
    logo->setStyleSheet(QStringLiteral("color: white; font-size: 24px; font-weight: bold; background: transparent; border: none;"));
    auto *company = new QLabel(QStringLiteral("RedFlame Protection"), this);
    company->setGeometry(22, 62, 160, 22);
    company->setStyleSheet(QStringLiteral("color: #9AA4AE; font-size: 13px; background: transparent; border: none;"));

    const QString buttonStyle = QStringLiteral("QPushButton { background-color: transparent; color: #E5E7EB; border: none; text-align: left; padding-left: 12px; font-size: 14px; } QPushButton:hover { background-color: #30363C; border-radius: 7px; }");
    auto *menu = new QPushButton(QStringLiteral("Menu principal"), this);
    menu->setGeometry(14, 105, 184, 42); menu->setStyleSheet(buttonStyle); menu->setCursor(Qt::PointingHandCursor);
    auto *logout = new QPushButton(QStringLiteral("Quitter"), this);
    logout->setGeometry(14, 155, 184, 42); logout->setStyleSheet(buttonStyle); logout->setCursor(Qt::PointingHandCursor);

    // Même animation que le menu principal : remplissage rouge au survol, halo, teinte sombre au clic
    new BoutonMenuAnime(menu, false);
    new BoutonMenuAnime(logout, false);

    m_info = new QLabel(this);
    m_info->setGeometry(22, 210, 166, 60); m_info->setWordWrap(true);
    m_info->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_info->setStyleSheet(QStringLiteral("color: #9AA4AE; font-size: 12px; background: transparent; border: none;"));
    m_info->hide();
    connect(menu, &QPushButton::clicked, this, &SidebarFrame::menuRequested);
    connect(logout, &QPushButton::clicked, this, &SidebarFrame::logoutRequested);
}

void SidebarFrame::setInfo(const QString &text)
{
    m_info->setText(text);
    m_info->setVisible(!text.isEmpty());
}

// Identifiant généré par la séquence Oracle SEQ_EMPLOYE
QString Employe::prochainId()
{
    QSqlQuery q(Connexion::oracle());
    if (q.exec("SELECT SEQ_EMPLOYE.NEXTVAL FROM DUAL") && q.next())
        return q.value(0).toString();
    s_erreur = q.lastError().text();
    return QString();
}

// ------------------------------------------------------------------ CREATE

bool Employe::ajouter()
{
    if (id.isEmpty()) id = prochainId();
    if (id.isEmpty()) return false;

    QSqlQuery q(Connexion::oracle());

    q.prepare(QString(
                  "INSERT INTO EMPLOYE(%1) VALUES(?,?,?,?,?,?,?,?,?,?,?)"
                  ).arg(kCols));

    q.addBindValue(id.toInt());
    q.addBindValue(nom);
    q.addBindValue(prenom);
    q.addBindValue(telephone);
    q.addBindValue(email);
    q.addBindValue(grade);
    q.addBindValue(disponibilite);
    q.addBindValue(age);
    q.addBindValue(heures);
    q.addBindValue(conges);
    q.addBindValue(poste);

    return lancer(q);
}


// ------------------------------------------------------------------ UPDATE
bool Employe::modifier() const
{

    QSqlQuery q(Connexion::oracle());

    q.prepare("UPDATE EMPLOYE SET "
              "NOM=?, PRENOM=?, TELEPHONE=?, EMAIL=?, "
              "GRADE=?, DISPONIBILITE=?, AGE=?, "
              "HEURES_TRAVAIL_SEMAINE=?, JOURS_CONGE_RESTANTS=?, POSTE=? "
              "WHERE ID_EMPLOYE=?");

    q.addBindValue(nom);
    q.addBindValue(prenom);
    q.addBindValue(telephone);
    q.addBindValue(email);
    q.addBindValue(grade);
    q.addBindValue(disponibilite);
    q.addBindValue(age);
    q.addBindValue(heures);
    q.addBindValue(conges);
    q.addBindValue(poste);
    q.addBindValue(id.toInt());

    return lancer(q) && q.numRowsAffected() > 0;

}

// ------------------------------------------------------------------ DELETE
bool Employe::supprimer(const QString &id)
{
    QSqlQuery q(Connexion::oracle());
    q.prepare("DELETE FROM EMPLOYE WHERE ID_EMPLOYE=?");
    q.addBindValue(id.toInt());
    return lancer(q) && q.numRowsAffected() > 0;
}

// ------------------------------------------------------------------ READ
Employe Employe::trouver(const QString &id)
{
    QSqlQuery q(Connexion::oracle());
    q.prepare(QString("SELECT %1 FROM EMPLOYE WHERE ID_EMPLOYE=?").arg(kCols));
    q.addBindValue(id.toInt());
    q.exec();
    return q.next() ? depuis(q) : Employe();
}

// ------------------------------------------------------------------ BADGE RFID
bool Employe::uidValide(const QString &uid)
{
    static const QRegularExpression re("^[0-9A-F]{8,20}$");
    return re.match(uid).hasMatch();
}

bool Employe::trouverParBadge(const QString &uid, Employe &resultat, QString *erreur)
{
    resultat = Employe();
    if (!uidValide(uid)) return false;                 // contrôle de saisie : jamais de requête avec un UID mal formé

    QSqlQuery q(Connexion::oracle());
    q.prepare(QString("SELECT %1 FROM EMPLOYE WHERE BADGE_UID=?").arg(kCols));
    q.addBindValue(uid);
    if (!lancer(q)) {
        if (erreur) *erreur = s_erreur;
        return false;
    }
    if (!q.next()) return false;
    resultat = depuis(q);
    return true;
}

bool Employe::definirBadge(const QString &id, const QString &uid, QString *erreur)
{
    const QString u = uid.trimmed().toUpper();
    if (!u.isEmpty() && !uidValide(u)) {
        if (erreur) *erreur = "UID invalide : 8 à 20 caractères hexadécimaux (0-9, A-F).";
        return false;
    }

    QSqlQuery q(Connexion::oracle());
    if (u.isEmpty()) {
        q.prepare("UPDATE EMPLOYE SET BADGE_UID=NULL WHERE ID_EMPLOYE=?");
        q.addBindValue(id.toInt());
    } else {
        q.prepare("UPDATE EMPLOYE SET BADGE_UID=? WHERE ID_EMPLOYE=?");
        q.addBindValue(u);
        q.addBindValue(id.toInt());
    }
    if (!lancer(q)) {
        if (erreur) *erreur = s_erreur.contains("ORA-00001") ? "ce badge est déjà associé à un autre employé." : s_erreur;
        return false;
    }
    return q.numRowsAffected() > 0;
}

QVector<Employe> Employe::lister()
{
    QSqlQuery q(Connexion::oracle());
    q.exec(QString("SELECT %1 FROM EMPLOYE ORDER BY NOM, PRENOM").arg(kCols));
    QVector<Employe> r;
    while (q.next()) r.append(depuis(q));
    return r;
}

bool Employe::emailExiste(const QString &email, const QString &sauf)
{
    QSqlQuery q(Connexion::oracle());
    q.prepare("SELECT COUNT(*) FROM EMPLOYE WHERE LOWER(EMAIL)=? AND ID_EMPLOYE<>?");
    q.addBindValue(email.trimmed().toLower());
    q.addBindValue(sauf.toInt());     // 0 si vide (création)
    q.exec();
    return q.next() && q.value(0).toInt() > 0;
}

bool Employe::emailValide(const QString &email)
{
    static const QRegularExpression re(R"(^[A-Za-z0-9._%+\-]+@[A-Za-z0-9\-]+(\.[A-Za-z0-9\-]+)*\.[A-Za-z]{2,}$)");
    return re.match(email.trimmed()).hasMatch();
}

bool Employe::telephoneValide(const QString &telephone)
{
    QString t = telephone.trimmed();
    t.remove(' ');                       // les espaces de présentation (20 123 456) sont tolérés
    static const QRegularExpression re("^[0-9]{8,15}$");
    return re.match(t).hasMatch();
}

bool Employe::nomValide(const QString &nom)
{
    const QString n = nom.trimmed();
    static const QRegularExpression re(QStringLiteral("^\\p{L}[\\p{L} '\\-]*$"));
    return n.length() >= 2 && n.length() <= 40 && re.match(n).hasMatch();
}

// ======================================================================
// MÉTIERS INNOVANTS : recherche, tri par grade, export Excel, statistiques
// ======================================================================

// Ordre hiérarchique des grades pour le tri (cohérent avec la contrainte CK_EMPLOYE_GRADE)
static const char *kOrdreGrade =
    "CASE GRADE WHEN 'Caporal' THEN 1 WHEN 'Sergent' THEN 2 "
    "WHEN 'Lieutenant' THEN 3 WHEN 'Capitaine' THEN 4 ELSE 5 END";

// Prépare le texte pour un LIKE : majuscules, et % _ \ sont traités comme des caractères ordinaires
static QString motifLike(const QString &texte)
{
    QString t = texte.trimmed().toUpper();
    t.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    t.replace(QLatin1Char('%'), QStringLiteral("\\%"));
    t.replace(QLatin1Char('_'), QStringLiteral("\\_"));
    return t;
}

// Requête commune à la recherche et au tri
static QVector<Employe> requeteEmployes(const QString &texte, const QString &orderBy)
{
    QVector<Employe> r;
    const QString motif = motifLike(texte);
    const bool filtre = !motif.isEmpty();

    QString sql = QString("SELECT %1 FROM EMPLOYE").arg(kCols);
    if (filtre)
        sql += " WHERE UPPER(NOM) LIKE ? ESCAPE '\\'";      // recherche sur le nom uniquement
    sql += " ORDER BY " + orderBy;

    QSqlQuery q(Connexion::oracle());
    q.prepare(sql);
    if (filtre) {
        const QString p = "%" + motif + "%";
        q.addBindValue(p);
    }
    if (!lancer(q)) return r;
    while (q.next()) r.append(depuis(q));
    return r;
}

// ------------------------------------------------------------------ 1) RECHERCHE
QVector<Employe> Employe::rechercher(const QString &nom)
{
    return requeteEmployes(nom, "NOM, PRENOM");
}

// ------------------------------------------------------------------ 2) TRI PAR GRADE
QVector<Employe> Employe::trierParGrade(bool croissant, const QString &nom)
{
    const QString ordre = QString("%1 %2, NOM, PRENOM").arg(QString::fromLatin1(kOrdreGrade), croissant ? QStringLiteral("ASC") : QStringLiteral("DESC"));
    return requeteEmployes(nom, ordre);
}

// ------------------------------------------------------------------ 4) STATISTIQUES
QStringList Employe::disponibilites() { return {"Disponible", "En intervention", "Indisponible"}; }
QStringList Employe::grades()         { return {"Caporal", "Sergent", "Lieutenant", "Capitaine"}; }

static QMap<QString, int> compterPar(const char *colonne)
{
    QMap<QString, int> m;
    QSqlQuery q(Connexion::oracle());
    if (!q.exec(QString("SELECT %1, COUNT(*) FROM EMPLOYE GROUP BY %1").arg(colonne))) {
        s_erreur = q.lastError().text();
        return m;
    }
    while (q.next()) m[q.value(0).toString()] = q.value(1).toInt();
    return m;
}

QMap<QString, int> Employe::statistiquesParDisponibilite() { return compterPar("DISPONIBILITE"); }
QMap<QString, int> Employe::statistiquesParGrade()         { return compterPar("GRADE"); }

// ------------------------------------------------------------------ 3) EXPORT EXCEL (.xlsx)
// Un fichier .xlsx est une archive ZIP de fichiers XML : on l'écrit directement (ZIP « stocké »,
// sans compression) afin de ne dépendre d'aucune bibliothèque externe.

static quint32 crc32Xlsx(const QByteArray &donnees)
{
    static quint32 table[256];
    static bool prete = false;
    if (!prete) {
        for (quint32 i = 0; i < 256; ++i) {
            quint32 c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            table[i] = c;
        }
        prete = true;
    }
    quint32 crc = 0xFFFFFFFFu;
    for (char b : donnees) crc = table[(crc ^ quint8(b)) & 0xFF] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

static void ecrire16(QByteArray &o, quint16 v)
{
    o.append(char(v & 0xFF));
    o.append(char((v >> 8) & 0xFF));
}

static void ecrire32(QByteArray &o, quint32 v)
{
    ecrire16(o, quint16(v & 0xFFFF));
    ecrire16(o, quint16(v >> 16));
}

static QByteArray creerZip(const QVector<QPair<QString, QByteArray>> &fichiers)
{
    QByteArray zip, central;
    for (const auto &f : fichiers) {
        const QByteArray nom = f.first.toUtf8();
        const quint32 crc = crc32Xlsx(f.second);
        const quint32 taille = quint32(f.second.size());
        const quint32 decalage = quint32(zip.size());

        // En-tête local
        ecrire32(zip, 0x04034b50);
        ecrire16(zip, 20); ecrire16(zip, 0); ecrire16(zip, 0);      // version, options, méthode 0 = stocké
        ecrire16(zip, 0); ecrire16(zip, 0x21);                      // heure, date (01/01/1980)
        ecrire32(zip, crc); ecrire32(zip, taille); ecrire32(zip, taille);
        ecrire16(zip, quint16(nom.size())); ecrire16(zip, 0);
        zip.append(nom);
        zip.append(f.second);

        // Entrée du répertoire central
        ecrire32(central, 0x02014b50);
        ecrire16(central, 20); ecrire16(central, 20); ecrire16(central, 0); ecrire16(central, 0);
        ecrire16(central, 0); ecrire16(central, 0x21);
        ecrire32(central, crc); ecrire32(central, taille); ecrire32(central, taille);
        ecrire16(central, quint16(nom.size())); ecrire16(central, 0); ecrire16(central, 0);
        ecrire16(central, 0); ecrire16(central, 0); ecrire32(central, 0);
        ecrire32(central, decalage);
        central.append(nom);
    }
    const quint32 debutCentral = quint32(zip.size());
    zip.append(central);
    ecrire32(zip, 0x06054b50);
    ecrire16(zip, 0); ecrire16(zip, 0);
    ecrire16(zip, quint16(fichiers.size())); ecrire16(zip, quint16(fichiers.size()));
    ecrire32(zip, quint32(central.size()));
    ecrire32(zip, debutCentral);
    ecrire16(zip, 0);
    return zip;
}

// Styles de cellules (index dans cellXfs de styles.xml ci-dessous)
enum StyleXlsx { StDefaut = 0, StTitre, StSousTitre, StLibelle, StValeur, StParagraphe, StSignature };

static QString celluleTexte(const QString &ref, const QString &texte, int style)
{
    return QString("<c r=\"%1\" s=\"%2\" t=\"inlineStr\"><is><t xml:space=\"preserve\">%3</t></is></c>")
    .arg(ref, QString::number(style), texte.toHtmlEscaped());
}

static QString ligneXlsx(int numero, const QString &cellules, int hauteur = 0)
{
    const QString ht = hauteur > 0 ? QString(" ht=\"%1\" customHeight=\"1\"").arg(hauteur) : QString();
    return QString("<row r=\"%1\"%2>%3</row>").arg(QString::number(numero), ht, cellules);
}

bool Employe::exporterAttestationExcel(const QString &chemin) const
{
    if (id.isEmpty()) { s_erreur = "aucun employé sélectionné."; return false; }

    const QString date = QDate::currentDate().toString("dd/MM/yyyy");
    const QString posteAff = poste.isEmpty() ? QStringLiteral("-") : poste;

    QString lignes;
    QStringList fusions;
    int n = 1;

    lignes += ligneXlsx(n, celluleTexte("A1", "A.X.I.S - RedFlame Protection", StTitre), 34);
    fusions << "A1:B1"; ++n;
    lignes += ligneXlsx(n, celluleTexte("A2", "ATTESTATION DE PRÉSENCE", StSousTitre), 28);
    fusions << "A2:B2"; ++n;
    lignes += ligneXlsx(n, celluleTexte("A3", "Établie le " + date, StDefaut)); ++n;
    ++n;                                                            // ligne vide

    const QVector<QPair<QString, QString>> champs = {
                                                      {"Matricule", id}, {"Nom", nom}, {"Prénom", prenom}, {"Grade", grade}, {"Poste", posteAff},
                                                      {"Email", email}, {"Téléphone", telephone}, {"Âge", QString::number(age) + " ans"},
                                                      {"Disponibilité", disponibilite},
                                                      {"Heures de travail par semaine", QString::number(heures) + " h"},
                                                      {"Congés restants", QString::number(conges) + " j"}};
    for (const auto &ch : champs) {
        const QString r = QString::number(n);
        lignes += ligneXlsx(n, celluleTexte("A" + r, ch.first, StLibelle) + celluleTexte("B" + r, ch.second, StValeur), 22);
        ++n;
    }
    ++n;                                                            // ligne vide

    const QString texte = QString("Nous attestons que %1, de grade %2, fait partie de l'effectif de la caserne "
                                  "RedFlame Protection. Statut actuel : %3 ; durée de travail hebdomadaire : %4 heures.")
                              .arg(nomComplet(), grade, disponibilite, QString::number(heures));
    lignes += ligneXlsx(n, celluleTexte("A" + QString::number(n), texte, StParagraphe), 64);
    fusions << QString("A%1:B%1").arg(n); ++n;
    ++n;
    lignes += ligneXlsx(n, celluleTexte("B" + QString::number(n), "Le chef de caserne", StSignature)); ++n;

    QString fusionsXml = QString("<mergeCells count=\"%1\">").arg(fusions.size());
    for (const QString &f : fusions) fusionsXml += "<mergeCell ref=\"" + f + "\"/>";
    fusionsXml += "</mergeCells>";

    const QString entete = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n");
    const QString nsMain = QStringLiteral("http://schemas.openxmlformats.org/spreadsheetml/2006/main");
    const QString nsRel  = QStringLiteral("http://schemas.openxmlformats.org/package/2006/relationships");
    const QString nsDoc  = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships");

    const QString feuille = entete +
                            "<worksheet xmlns=\"" + nsMain + "\">"
                                                             "<sheetViews><sheetView workbookViewId=\"0\" showGridLines=\"0\"/></sheetViews>"
                                                             "<sheetFormatPr defaultRowHeight=\"18\"/>"
                                                             "<cols><col min=\"1\" max=\"1\" width=\"32\" customWidth=\"1\"/><col min=\"2\" max=\"2\" width=\"48\" customWidth=\"1\"/></cols>"
                                                             "<sheetData>" + lignes + "</sheetData>" + fusionsXml +
                            "<pageMargins left=\"0.7\" right=\"0.7\" top=\"0.75\" bottom=\"0.75\" header=\"0.3\" footer=\"0.3\"/>"
                            "</worksheet>";

    const QString styles = entete + QStringLiteral(R"xml(<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">
<fonts count="4">
<font><sz val="11"/><name val="Calibri"/></font>
<font><b/><sz val="18"/><color rgb="FFC00000"/><name val="Calibri"/></font>
<font><b/><sz val="14"/><name val="Calibri"/></font>
<font><b/><sz val="11"/><name val="Calibri"/></font>
</fonts>
<fills count="3">
<fill><patternFill patternType="none"/></fill>
<fill><patternFill patternType="gray125"/></fill>
<fill><patternFill patternType="solid"><fgColor rgb="FFEEEEEE"/><bgColor indexed="64"/></patternFill></fill>
</fills>
<borders count="2">
<border><left/><right/><top/><bottom/><diagonal/></border>
<border><left style="thin"><color auto="1"/></left><right style="thin"><color auto="1"/></right><top style="thin"><color auto="1"/></top><bottom style="thin"><color auto="1"/></bottom><diagonal/></border>
</borders>
<cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs>
<cellXfs count="7">
<xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/>
<xf numFmtId="0" fontId="1" fillId="0" borderId="0" xfId="0" applyFont="1" applyAlignment="1"><alignment horizontal="center" vertical="center"/></xf>
<xf numFmtId="0" fontId="2" fillId="0" borderId="0" xfId="0" applyFont="1" applyAlignment="1"><alignment horizontal="center" vertical="center"/></xf>
<xf numFmtId="0" fontId="3" fillId="2" borderId="1" xfId="0" applyFont="1" applyFill="1" applyBorder="1" applyAlignment="1"><alignment vertical="center"/></xf>
<xf numFmtId="0" fontId="0" fillId="0" borderId="1" xfId="0" applyBorder="1" applyAlignment="1"><alignment horizontal="left" vertical="center" wrapText="1"/></xf>
<xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0" applyAlignment="1"><alignment horizontal="left" vertical="top" wrapText="1"/></xf>
<xf numFmtId="0" fontId="3" fillId="0" borderId="0" xfId="0" applyFont="1" applyAlignment="1"><alignment horizontal="right"/></xf>
</cellXfs>
<cellStyles count="1"><cellStyle name="Normal" xfId="0" builtinId="0"/></cellStyles>
</styleSheet>)xml");

    const QString typesXml = entete +
                             "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                             "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                             "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                             "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
                             "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
                             "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>"
                             "</Types>";

    const QString relsRacine = entete +
                               "<Relationships xmlns=\"" + nsRel + "\">"
                                                                   "<Relationship Id=\"rId1\" Type=\"" + nsDoc + "/officeDocument\" Target=\"xl/workbook.xml\"/>"
                                         "</Relationships>";

    const QString classeur = entete +
                             "<workbook xmlns=\"" + nsMain + "\" xmlns:r=\"" + nsDoc + "\">"
                                                                                       "<sheets><sheet name=\"Attestation\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>";

    const QString relsClasseur = entete +
                                 "<Relationships xmlns=\"" + nsRel + "\">"
                                                                     "<Relationship Id=\"rId1\" Type=\"" + nsDoc + "/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
                                           "<Relationship Id=\"rId2\" Type=\"" + nsDoc + "/styles\" Target=\"styles.xml\"/>"
                                           "</Relationships>";

    const QByteArray zip = creerZip({
        {"[Content_Types].xml", typesXml.toUtf8()},
        {"_rels/.rels", relsRacine.toUtf8()},
        {"xl/workbook.xml", classeur.toUtf8()},
        {"xl/_rels/workbook.xml.rels", relsClasseur.toUtf8()},
        {"xl/styles.xml", styles.toUtf8()},
        {"xl/worksheets/sheet1.xml", feuille.toUtf8()}});

    QFile f(chemin);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        s_erreur = "impossible d'écrire le fichier (est-il ouvert dans Excel ?).";
        return false;
    }
    const bool ok = f.write(zip) == zip.size();
    f.close();
    if (!ok) s_erreur = "écriture incomplète du fichier.";
    return ok;
}

// ======================================================================
// AUTHENTIFICATION, MOT DE PASSE OUBLIÉ, DROITS D'ACCÈS
// (colonnes POSTE et MOT_DE_PASSE : voir sql/oracle_login.sql)
// ======================================================================

// Empreinte SHA-256 salée avec l'identifiant : le mot de passe n'est jamais stocké en clair
static QString hacherMotDePasse(const QString &id, const QString &motDePasse)
{
    const QByteArray donnees = (QString::number(id.toInt()) + ":" + motDePasse).toUtf8();
    return QString::fromLatin1(QCryptographicHash::hash(donnees, QCryptographicHash::Sha256).toHex());
}

// La réponse secrète est comparée sans tenir compte des majuscules, des accents ni des espaces en trop
static QString normaliserReponse(const QString &reponse)
{
    QString s;
    for (const QChar ch : reponse.simplified().toLower().normalized(QString::NormalizationForm_D))
        if (ch.category() != QChar::Mark_NonSpacing)
            s += ch;
    return s;
}

static QString hacherReponse(const QString &id, const QString &reponse)
{
    const QByteArray donnees = (QString::number(id.toInt()) + ":rep:" + normaliserReponse(reponse)).toUtf8();
    return QString::fromLatin1(QCryptographicHash::hash(donnees, QCryptographicHash::Sha256).toHex());
}

// Raccourci développeur : aucune vérification de mot de passe, seul un vrai compte « Chef de caserne »
// existant en base est utilisé (mêmes droits que la vraie session) ; invisible dans l'interface.
bool Employe::connexionDev(SessionEmploye &session)
{
    QSqlQuery q(Connexion::oracle());
    q.prepare("SELECT ID_EMPLOYE, NOM, PRENOM FROM EMPLOYE WHERE POSTE = ? "
              "AND ROWNUM = 1 ORDER BY ID_EMPLOYE");
    q.addBindValue(QStringLiteral("Chef de caserne"));
    if (!q.exec() || !q.next()) {
        s_erreur = QStringLiteral("Aucun compte Chef de caserne en base.");
        return false;
    }
    session.sansQuestion = false;
    session.id = q.value(0).toString();
    session.nomComplet = (q.value(2).toString() + " " + q.value(1).toString()).trimmed();
    session.role = QStringLiteral("Chef de caserne");
    return true;
}

bool Employe::authentifier(const QString &email, const QString &motDePasse, SessionEmploye &session)
{
    static const QString refus = QStringLiteral("Email ou mot de passe incorrect.");

    QSqlQuery q(Connexion::oracle());
    q.prepare("SELECT ID_EMPLOYE, NOM, PRENOM, MOT_DE_PASSE, POSTE, QUESTION_SECRETE "
              "FROM EMPLOYE WHERE LOWER(EMAIL)=?");
    q.addBindValue(email.trimmed().toLower());
    if (!lancer(q)) return false;                       // erreur SQL (ex. script oracle_login.sql non exécuté)
    if (!q.next()) { s_erreur = refus; return false; }

    const QString id = q.value(0).toString();
    const QString hash = q.value(3).toString();
    if (hash.isEmpty()) {
        s_erreur = "Aucun mot de passe n'est défini pour ce compte : cliquez sur « Mot de passe oublié ? ».";
        return false;
    }
    if (hash != hacherMotDePasse(id, motDePasse)) { s_erreur = refus; return false; }

    // Le poste de l'employé donne ses droits : il doit avoir accès à au moins un module
    const QString poste = q.value(4).toString();
    bool acces = false;
    for (int m = 0; m < 5; ++m) acces = acces || moduleAutorise(poste, m);
    if (!acces) {
        s_erreur = poste.isEmpty()
        ? QStringLiteral("Aucun poste n'est défini pour ce compte.")
        : QStringLiteral("Le poste « %1 » n'a accès à aucun module de l'application.").arg(poste);
        return false;
    }

    session.id = id;
    session.nomComplet = (q.value(2).toString() + " " + q.value(1).toString()).trimmed();
    session.role = poste;
    session.sansQuestion = q.value(5).toString().isEmpty();
    return true;
}

QStringList Employe::questionsSecretes()
{
    return {"Quel est le nom de votre premier animal de compagnie ?",
            "Quelle est votre ville de naissance ?",
            "Quel est le prénom de votre meilleur ami d'enfance ?",
            "Quel est le nom de votre école primaire ?",
            "Quel est votre plat préféré ?"};
}

bool Employe::definirQuestionSecrete(const QString &id, const QString &question, const QString &reponse)
{
    QSqlQuery u(Connexion::oracle());
    u.prepare("UPDATE EMPLOYE SET QUESTION_SECRETE=?, REPONSE_SECRETE=? WHERE ID_EMPLOYE=?");
    u.addBindValue(question);
    u.addBindValue(hacherReponse(id, reponse));
    u.addBindValue(id.toInt());
    return lancer(u) && u.numRowsAffected() > 0;
}

QString Employe::questionSecrete(const QString &email)
{
    QSqlQuery q(Connexion::oracle());
    q.prepare("SELECT QUESTION_SECRETE FROM EMPLOYE WHERE LOWER(EMAIL)=?");
    q.addBindValue(email.trimmed().toLower());
    if (!lancer(q)) return QString();
    if (!q.next() || q.value(0).toString().isEmpty()) {
        s_erreur = "Aucune question secrète n'est définie pour cet email.";
        return QString();
    }
    return q.value(0).toString();
}

bool Employe::reinitialiserMotDePasse(const QString &email, const QString &reponse, const QString &nouveau)
{
    QSqlQuery q(Connexion::oracle());
    q.prepare("SELECT ID_EMPLOYE, REPONSE_SECRETE FROM EMPLOYE WHERE LOWER(EMAIL)=?");
    q.addBindValue(email.trimmed().toLower());
    if (!lancer(q)) return false;

    const QString id = q.next() ? q.value(0).toString() : QString();
    const QString attendue = id.isEmpty() ? QString() : q.value(1).toString();
    if (attendue.isEmpty() || attendue != hacherReponse(id, reponse)) {
        s_erreur = "Réponse incorrecte.";
        return false;
    }
    return changerMotDePasse(id, nouveau);
}

bool Employe::aucunEmploye()
{
    QSqlQuery q(Connexion::oracle());
    return q.exec("SELECT COUNT(*) FROM EMPLOYE") && q.next() && q.value(0).toInt() == 0;
}

bool Employe::creerCompte(Employe e, const QString &motDePasse, const QString &question, const QString &reponse,
                          bool *activation)
{
    if (activation) *activation = false;

    // Employé déjà ajouté par le chef de caserne, mais sans mot de passe : activation de son compte
    QSqlQuery ex(Connexion::oracle());
    ex.prepare("SELECT ID_EMPLOYE, MOT_DE_PASSE, TELEPHONE FROM EMPLOYE WHERE LOWER(EMAIL)=?");
    ex.addBindValue(e.email.trimmed().toLower());
    if (!lancer(ex)) return false;
    if (ex.next()) {
        QString telFiche = ex.value(2).toString();
        QString telSaisi = e.telephone;
        telFiche.remove(' ');
        telSaisi.remove(' ');
        if (!ex.value(1).toString().isEmpty()) { s_erreur = "Un compte existe déjà avec cet email."; return false; }
        if (telFiche != telSaisi) { s_erreur = "Le téléphone ne correspond pas à la fiche de cet employé."; return false; }

        const QString idExistant = ex.value(0).toString();
        QSqlQuery a(Connexion::oracle());
        a.prepare("UPDATE EMPLOYE SET MOT_DE_PASSE=?, QUESTION_SECRETE=?, REPONSE_SECRETE=? WHERE ID_EMPLOYE=?");
        a.addBindValue(hacherMotDePasse(idExistant, motDePasse));
        a.addBindValue(question);
        a.addBindValue(hacherReponse(idExistant, reponse));
        a.addBindValue(idExistant.toInt());
        if (!lancer(a) || a.numRowsAffected() <= 0) return false;
        journaliser(e.nomComplet(), "a activé son compte");
        if (activation) *activation = true;
        return true;
    }

    // Valeurs par défaut d'un nouveau compte : aucun accès aux modules tant qu'un chef de caserne n'a pas attribué un poste.
    // Exception : sur une base vide, le premier compte créé devient Chef de caserne (il pourra ensuite créer les autres).
    const bool premier = aucunEmploye();
    e.id.clear();
    e.poste = premier ? "Chef de caserne" : "Pompier";
    e.grade = premier ? "Capitaine" : "Caporal";
    e.disponibilite = "Disponible";
    e.heures = 0;
    e.conges = 18;
    if (!e.ajouter()) return false;

    QSqlQuery u(Connexion::oracle());
    u.prepare("UPDATE EMPLOYE SET MOT_DE_PASSE=?, QUESTION_SECRETE=?, REPONSE_SECRETE=? WHERE ID_EMPLOYE=?");
    u.addBindValue(hacherMotDePasse(e.id, motDePasse));
    u.addBindValue(question);
    u.addBindValue(hacherReponse(e.id, reponse));
    u.addBindValue(e.id.toInt());
    if (!lancer(u) || u.numRowsAffected() <= 0) {
        const QString erreur = s_erreur;
        supprimer(e.id);                       // on n'efface pas un compte à moitié créé
        s_erreur = erreur;
        return false;
    }
    journaliser(e.nomComplet(), "a créé son compte");
    return true;
}

bool Employe::changerMotDePasse(const QString &id, const QString &nouveau)
{
    QSqlQuery u(Connexion::oracle());
    u.prepare("UPDATE EMPLOYE SET MOT_DE_PASSE=? WHERE ID_EMPLOYE=?");
    u.addBindValue(hacherMotDePasse(id, nouveau));
    u.addBindValue(id.toInt());
    return lancer(u) && u.numRowsAffected() > 0;
}

// Droits d'accès (cahier de spécification, tableau des exigences fonctionnelles) :
//   Employés      : Administrateur, Chef de caserne, Chef d'équipe
//   Interventions : Opérateur de dispatch, Chef de caserne
//   Véhicules     : Chef de caserne, Administrateur
//   Matériels     : Pompier, Chef de caserne
//   Gardes        : Administrateur, Chef de caserne
//   Technicien    : accès au module Véhicules (entretiens des véhicules)
bool Employe::moduleAutorise(const QString &poste, int module)
{
    static const QMap<QString, QList<int>> droits = {
        {"Administrateur",         {0, 2, 4}},
        {"Chef d'équipe",          {0}},
        {"Chef de caserne",        {0, 1, 2, 3, 4}},
        {"Opérateur de dispatch",  {1}},
        {"Pompier",                {3}},
        {"Technicien",             {2}}
    };
    return droits.value(poste).contains(module);
}

QStringList Employe::modulesAutorises(const QString &poste)
{
    static const QStringList noms = { "Employés", "Interventions", "Véhicules", "Matériels", "Gardes" };
    QStringList resultat;
    for (int i = 0; i < noms.size(); ++i)
        if (moduleAutorise(poste, i)) resultat << noms[i];
    return resultat;
}

// ======================================================================
// MINI-JOURNAL D'ACTIVITÉ
// Aucune table Oracle ni fichier à créer : les 50 dernières actions sont gardées dans les
// paramètres de l'application (QSettings), donc conservées après la fermeture du programme.
// ======================================================================

static const int kMaxJournal = 50;

bool Employe::journaliser(const QString &utilisateur, const QString &action)
{
    QSettings p("RedFlame", "AXIS");
    QStringList lignes = p.value("journal").toStringList();
    lignes.prepend(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss") + "|" + utilisateur + "|" + action);
    while (lignes.size() > kMaxJournal) lignes.removeLast();
    p.setValue("journal", lignes);
    return true;
}

QVector<EntreeJournal> Employe::dernieresActivites(int nombre)
{
    QVector<EntreeJournal> r;
    const QStringList lignes = QSettings("RedFlame", "AXIS").value("journal").toStringList();   // du plus récent au plus ancien
    for (const QString &l : lignes) {
        if (r.size() >= nombre) break;
        const QStringList champs = l.split('|');
        if (champs.size() < 3) continue;
        EntreeJournal e;
        e.date = QDateTime::fromString(champs[0], "yyyy-MM-dd HH:mm:ss");
        e.utilisateur = champs[1];
        e.action = champs.mid(2).join("|");
        r.append(e);
    }
    return r;
}

// ======================================================================
// INTERFACE DU MODULE EMPLOYÉS (fonctions de la fenêtre AXIS liées aux employés) :
// recherche / tri, statistiques, export de l'attestation, bandeau et journal du menu principal
// ======================================================================

// ------------------------------------------------------------------ Métiers innovants (interface)
void AXIS::initialiserMetiersEmployes()
{
    // --- Recherche + tri : barre d'outils entre le titre et le tableau
    leRechercheEmpl_ = new QLineEdit(ui->frmListeEmpl);
    leRechercheEmpl_->setPlaceholderText("Rechercher un employé par nom");
    leRechercheEmpl_->setClearButtonEnabled(true);
    cmbTriEmpl_ = new QComboBox(ui->frmListeEmpl);
    cmbTriEmpl_->addItems({"Tri par grade : croissant", "Tri par grade : décroissant"});

    auto *barre = new QHBoxLayout;
    barre->setSpacing(8);
    barre->addWidget(leRechercheEmpl_, 1);
    barre->addWidget(cmbTriEmpl_);
    auto *btnExport = new QPushButton("Exporter l'attestation (Excel)", ui->frmListeEmpl);
    btnExport->setCursor(Qt::PointingHandCursor);
    barre->addWidget(btnExport);

    // L'attestation concerne l'employé dont la ligne est sélectionnée dans le tableau
    ui->tblEmpl->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tblEmpl->setSelectionMode(QAbstractItemView::SingleSelection);
    connect(btnExport, &QPushButton::clicked, this, [this] {
        const int r = ui->tblEmpl->currentRow();
        if (r < 0 || !ui->tblEmpl->item(r, 0)) {
            QMessageBox::information(this, "Attestation", "Cliquez d'abord sur la ligne de l'employé dans le tableau.");
            return;
        }
        exporterAttestationEmploye(ui->tblEmpl->item(r, 0)->text());
    });
    qobject_cast<QVBoxLayout *>(ui->frmListeEmpl->layout())->insertLayout(1, barre);

    connect(leRechercheEmpl_, &QLineEdit::textChanged, this, [this] { rafraichirListe(); });
    connect(cmbTriEmpl_, &QComboBox::currentIndexChanged, this, [this] { rafraichirListe(); });

    // --- Statistiques : panneau sous la liste (anneau par disponibilité, barres verticales par grade)
    auto *panneau = new QFrame(ui->contentEmpl);
    panneau->setProperty("panel", true);
    auto *vPanneau = new QVBoxLayout(panneau);
    vPanneau->setContentsMargins(16, 14, 16, 16);
    vPanneau->setSpacing(10);

    auto *titre = new QLabel("Statistiques des employés", panneau);
    titre->setProperty("h2", true);
    vPanneau->addWidget(titre);

    const QString styleSousTitre = "font-weight: bold; color: #b0b3b8; background: transparent; border: none;";

    auto *colDispo = new QVBoxLayout;
    auto *lblDispo = new QLabel("Répartition par disponibilité", panneau);
    lblDispo->setStyleSheet(styleSousTitre);
    colDispo->addWidget(lblDispo);
    auto *ligneAnneau = new QHBoxLayout;
    ligneAnneau->setSpacing(14);
    donutDispoEmpl_ = new QLabel(panneau);
    donutDispoEmpl_->setFixedSize(120, 120);
    donutDispoEmpl_->setStyleSheet("background: transparent; border: none;");
    legendDispoEmpl_ = new QLabel(panneau);
    legendDispoEmpl_->setStyleSheet("background: transparent; border: none;");
    ligneAnneau->addWidget(donutDispoEmpl_, 0, Qt::AlignTop);
    ligneAnneau->addWidget(legendDispoEmpl_, 1, Qt::AlignVCenter);
    colDispo->addLayout(ligneAnneau);
    colDispo->addStretch(1);

    auto *colGrade = new QVBoxLayout;
    auto *lblGrade = new QLabel("Répartition par grade", panneau);
    lblGrade->setStyleSheet(styleSousTitre);
    colGrade->addWidget(lblGrade);
    barresGradeEmpl_ = new BarChartWidget(panneau);
    barresGradeEmpl_->setMinimumHeight(230);
    colGrade->addWidget(barresGradeEmpl_, 1);

    auto *ligne = new QHBoxLayout;
    ligne->setSpacing(24);
    ligne->addLayout(colDispo, 1);
    ligne->addLayout(colGrade, 1);
    vPanneau->addLayout(ligne);

    qobject_cast<QVBoxLayout *>(ui->contentEmpl->layout())->addWidget(panneau);
}

// Anneau (répartition des employés par disponibilité) : arcs colorés avec le total au centre
static QPixmap anneauEmployes(const QVector<int> &valeurs, const QVector<QColor> &couleurs, int taille)
{
    QPixmap px(taille, taille);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);

    int total = 0;
    for (int v : valeurs) total += v;
    const int epaisseur = taille / 6;
    const QRectF r(epaisseur / 2.0, epaisseur / 2.0, taille - epaisseur, taille - epaisseur);

    if (total == 0) {
        p.setPen(QPen(QColor("#3a3f45"), epaisseur));
        p.drawEllipse(r);
    } else {
        int debut = 90 * 16;                                       // départ en haut, sens horaire
        for (int i = 0; i < valeurs.size() && i < couleurs.size(); ++i) {
            const int etendue = -qRound(5760.0 * valeurs[i] / total);
            QPen stylo(couleurs[i], epaisseur);
            stylo.setCapStyle(Qt::FlatCap);
            p.setPen(stylo);
            p.drawArc(r, debut, etendue);
            debut += etendue;
        }
    }
    QFont f = p.font();
    f.setBold(true);
    f.setPixelSize(taille / 4);
    p.setFont(f);
    p.setPen(QColor("#E5E7EB"));
    p.drawText(px.rect(), Qt::AlignCenter, QString::number(total));
    return px;
}

void AXIS::rafraichirStatsEmployes()
{
    if (!donutDispoEmpl_ || !barresGradeEmpl_) return;

    // Anneau : disponibilité (vert / rouge / orange, comme les pastilles du tableau)
    const QStringList dispos = Employe::disponibilites();
    const QVector<QColor> couleurs = {QColor("#1f9d55"), QColor("#c81e1e"), QColor("#c2670f")};
    const QMap<QString, int> sd = Employe::statistiquesParDisponibilite();
    int total = 0;
    for (const QString &k : dispos) total += sd.value(k);

    QVector<int> valeurs;
    QString html = "<table cellspacing='4'>";
    for (int i = 0; i < dispos.size(); ++i) {
        const int n = sd.value(dispos[i]);
        valeurs.push_back(n);
        const int pct = total ? qRound(100.0 * n / total) : 0;
        html += QString("<tr><td><span style='color:%1'>●</span></td><td>%2 <b>%3</b> (%4%)</td></tr>")
                    .arg(couleurs[i].name(), dispos[i]).arg(n).arg(pct);
    }
    donutDispoEmpl_->setPixmap(anneauEmployes(valeurs, couleurs, 120));
    legendDispoEmpl_->setTextFormat(Qt::RichText);
    legendDispoEmpl_->setText(html + "</table>");

    // Barres verticales : effectif par grade
    const QMap<QString, int> sg = Employe::statistiquesParGrade();
    QVector<QPair<QString, int>> barres;
    for (const QString &g : Employe::grades()) barres.append({g, sg.value(g)});
    barresGradeEmpl_->setData(barres);
}

void AXIS::exporterAttestationEmploye(const QString &id)
{
    const Employe e = Employe::trouver(id);
    if (e.id.isEmpty()) return;

    QString base = e.nom + "_" + e.prenom;
    base.replace(QRegularExpression(QStringLiteral("[^\\p{L}0-9]+")), "_");
    QString chemin = QFileDialog::getSaveFileName(this, "Exporter l'attestation de présence",
                                                  "attestation_presence_" + base + ".xlsx", "Excel (*.xlsx)");
    if (chemin.isEmpty()) return;
    if (!chemin.endsWith(".xlsx", Qt::CaseInsensitive)) chemin += ".xlsx";

    if (!e.exporterAttestationExcel(chemin)) {
        QMessageBox::critical(this, "Erreur", "Export impossible : " + Employe::derniereErreur());
        return;
    }
    journaliserActivite("a exporté l'attestation de présence de " + e.nomComplet());
    QMessageBox::information(this, "Export", "Attestation de présence créée (ouvrable dans Excel) :\n" + chemin);
}

// ------------------------------------------------------------------ Menu principal : bandeau + mini-journal
void AXIS::initialiserMenuPrincipal()
{
    auto *lay = qobject_cast<QVBoxLayout *>(ui->PMenuEmpl->layout());

    // Image de fond du menu principal (ressources.qrc : fond_menu.png)
    installerFondPage(ui->PMenuEmpl, QStringLiteral(":/fond_menu.png"));

    // Bandeau : sous le titre « Bonjour Karim, Chef de caserne », la date, l'heure en direct et « Bonne garde / Bonne nuit »
    lblHorlogeMenu_ = new QLabel(ui->PMenuEmpl);
    lblHorlogeMenu_->setTextFormat(Qt::RichText);
    lblHorlogeMenu_->setStyleSheet("color: #9AA4AE; font-size: 14px; background: transparent; border: none;");
    lay->insertWidget(1, lblHorlogeMenu_);

    // Mini-journal d'activité : panneau placé au-dessus du bouton Quitter
    auto *panneau = new QFrame(ui->PMenuEmpl);
    panneau->setProperty("panel", true);
    panneau->setMinimumWidth(640);
    panneau->setMaximumWidth(900);
    auto *v = new QVBoxLayout(panneau);
    v->setContentsMargins(16, 14, 16, 14);
    v->setSpacing(6);
    auto *titre = new QLabel("Activité récente", panneau);
    titre->setProperty("h2", true);
    lblJournalMenu_ = new QLabel(panneau);
    lblJournalMenu_->setTextFormat(Qt::RichText);
    lblJournalMenu_->setWordWrap(true);
    lblJournalMenu_->setStyleSheet("color: #E5E7EB; font-size: 13px; background: transparent; border: none;");
    v->addWidget(titre);
    v->addWidget(lblJournalMenu_);
    lay->insertWidget(lay->count() - 1, panneau, 0, Qt::AlignHCenter);

    // L'heure se met à jour chaque seconde
    auto *horloge = new QTimer(this);
    connect(horloge, &QTimer::timeout, this, [this] { majBandeauMenu(); });
    horloge->start(1000);

    majBandeauMenu();
    rafraichirJournalMenu();

    // Boutons de module : design dynamique (fondu à l'ouverture du menu, remplissage + halo au survol)
    for (QPushButton *b : {ui->btnMenuEmpl, ui->btnMenuInterv, ui->btnMenuVehicule, ui->btnMenuMateriel, ui->btnMenuGarde})
        new BoutonMenuAnime(b);
    // Espacement réduit entre les boutons : le menu tient en plein écran sans que les boutons soient écrasés
    if (auto *listeBoutons = ui->PMenuEmpl->findChild<QVBoxLayout *>(QStringLiteral("lay12")))
        listeBoutons->setSpacing(12);
}

void AXIS::majBandeauMenu()
{
    if (!lblHorlogeMenu_) return;
    const QDateTime maintenant = QDateTime::currentDateTime();
    const int h = maintenant.time().hour();
    const bool jour = h >= 6 && h < 20;
    const QString salut = h < 18 ? QStringLiteral("Bonjour") : QStringLiteral("Bonsoir");
    const QString prenom = session_.nomComplet.section(' ', 0, 0);

    ui->lblBienvenueEmpl->setText(prenom.isEmpty() ? salut : salut + " " + prenom + ", " + session_.role);

    QString date = QLocale(QLocale::French).toString(maintenant.date(), "dddd d MMMM yyyy");
    if (!date.isEmpty()) date[0] = date[0].toUpper();
    const QString couleur = jour ? QStringLiteral("#f5b301") : QStringLiteral("#6ea8fe");
    const QString souhait = jour ? QStringLiteral("☀ Bonne garde") : QStringLiteral("☾ Bonne nuit");
    lblHorlogeMenu_->setText(QString("%1 &nbsp;·&nbsp; <b style='color:#E5E7EB'>%2</b> &nbsp;·&nbsp; <span style='color:%3'>%4</span>")
                                 .arg(date, maintenant.toString("HH:mm:ss"), couleur, souhait));
}

void AXIS::rafraichirJournalMenu()
{
    if (!lblJournalMenu_) return;
    const QVector<EntreeJournal> entrees = Employe::dernieresActivites(8);
    if (entrees.isEmpty()) {
        lblJournalMenu_->setText("<span style='color:#9AA4AE'>Aucune activité enregistrée pour le moment.</span>");
        return;
    }
    const QDate aujourdhui = QDate::currentDate();
    QString html;
    for (const EntreeJournal &e : entrees) {
        const QString quand = e.date.date() == aujourdhui
                                  ? "à " + e.date.toString("HH:mm")
                                  : "le " + e.date.toString("dd/MM") + " à " + e.date.toString("HH:mm");
        html += QString("• <b>%1</b> %2 <span style='color:#9AA4AE'>%3</span><br>")
                    .arg(e.utilisateur.section(' ', 0, 0).toHtmlEscaped(), e.action.toHtmlEscaped(), quand);
    }
    lblJournalMenu_->setText(html);
}

void AXIS::journaliserActivite(const QString &action)
{
    if (session_.nomComplet.isEmpty()) return;
    Employe::journaliser(session_.nomComplet, action);
    rafraichirJournalMenu();
}

void AXIS::definirUtilisateur(const SessionEmploye &session)
{
    session_ = session;
    majBandeauMenu();
    journaliserActivite("s'est connecté(e)");
    setWindowTitle("A.X.I.S - RedFlame Protection  |  " + session.nomComplet + " (" + session.role + ")");

    // Droits d'accès du cahier de spécification : seuls les modules autorisés pour le rôle sont affichés
    const QList<QPair<QPushButton *, int>> boutons = {
                                                       {ui->btnMenuEmpl, 0}, {ui->btnMenuInterv, 1}, {ui->btnMenuVehicule, 2},
                                                       {ui->btnMenuMateriel, 3}, {ui->btnMenuGarde, 4}};
    QList<int> autorises;
    for (const auto &b : boutons) {
        const bool ok = Employe::moduleAutorise(session.role, b.second);
        b.first->setVisible(ok);                                    // module non autorisé : bouton masqué
        if (ok) {
            b.first->setProperty("rangMenu", int(autorises.size()));     // ordre d'apparition (animation)
            autorises.append(b.second);
        }
    }

    // Un seul module autorisé : pas de menu principal, on ouvre directement la gestion correspondante
    if (autorises.size() == 1) {
        const int unique = autorises.first();

        const QList<QPushButton *> tous = ui->SWAxis->findChildren<QPushButton *>();
        for (QPushButton *p : tous) {                               // boutons « Menu principal » inutiles
            QString texte = p->text();
            texte.remove(QLatin1Char('&'));
            if (texte.trimmed().compare(QStringLiteral("Menu principal"), Qt::CaseInsensitive) == 0)
                p->hide();
        }

        // Sécurité : si le menu principal est demandé malgré tout, on revient à l'unique module
        const auto retourMenu = [this, unique]() {
            if (ui->SWAxis->currentIndex() == 0 && ui->stackedWidgetEmpl->currentIndex() == 0)
                QTimer::singleShot(0, this, [this, unique] { allerAuModule(unique); });
        };
        connect(ui->SWAxis, &QStackedWidget::currentChanged, this, retourMenu);
        connect(ui->stackedWidgetEmpl, &QStackedWidget::currentChanged, this, retourMenu);

        allerAuModule(unique);
    }
}

// ======================================================================
// PAGE DE CONNEXION (LoginDialog)
// ======================================================================

static const int kMaxEchecs = 5;

LoginDialog::LoginDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle("A.X.I.S - Connexion");
    setMinimumSize(560, 780);

    auto *racine = new QVBoxLayout(this);
    auto *carte = new QFrame(this);
    carte->setProperty("panel", true);
    carte->setFixedWidth(470);
    racine->addStretch(1);
    racine->addWidget(carte, 0, Qt::AlignHCenter);
    racine->addStretch(1);

    auto *v = new QVBoxLayout(carte);
    v->setContentsMargins(36, 36, 36, 30);
    v->setSpacing(12);

    const QString transparent = "background: transparent; border: none;";

    auto *logo = new QLabel(carte);
    logo->setAlignment(Qt::AlignCenter);
    logo->setStyleSheet(transparent);
    const QPixmap px(":/logo.png");
    if (!px.isNull()) logo->setPixmap(px.scaledToWidth(300, Qt::SmoothTransformation));
    v->addWidget(logo);

    auto *societe = new QLabel("RedFlame Protection", carte);
    societe->setAlignment(Qt::AlignCenter);
    societe->setStyleSheet("color: #9AA4AE; " + transparent);
    v->addWidget(societe);

    auto *titre = new QLabel("Connexion", carte);
    titre->setProperty("h2", true);
    titre->setStyleSheet(transparent);
    v->addWidget(titre);

    leEmail_ = new QLineEdit(carte);
    leEmail_->setPlaceholderText("Email");
    leEmail_->setMaxLength(80);
    leMdp_ = new QLineEdit(carte);
    leMdp_->setPlaceholderText("Mot de passe");
    leMdp_->setEchoMode(QLineEdit::Password);
    leMdp_->setMaxLength(60);
    v->addWidget(leEmail_);
    v->addWidget(leMdp_);

    auto *btnConnexion = new QPushButton("Se connecter", carte);
    btnConnexion->setProperty("primary", true);
    btnConnexion->setCursor(Qt::PointingHandCursor);
    btnConnexion->setDefault(true);
    v->addWidget(btnConnexion);

    auto *btnOublie = new QPushButton("Mot de passe oublié ?", carte);
    btnOublie->setProperty("link", true);
    btnOublie->setCursor(Qt::PointingHandCursor);
    v->addWidget(btnOublie);

    auto *btnCreer = new QPushButton("Créer un compte", carte);
    btnCreer->setProperty("link", true);
    btnCreer->setCursor(Qt::PointingHandCursor);
    v->addWidget(btnCreer);

    auto *btnQuitter = new QPushButton("Quitter", carte);
    btnQuitter->setCursor(Qt::PointingHandCursor);
    v->addWidget(btnQuitter);

    connect(btnConnexion, &QPushButton::clicked, this, &LoginDialog::seConnecter);
    connect(leEmail_, &QLineEdit::returnPressed, this, [this] { leMdp_->setFocus(); });
    connect(leMdp_, &QLineEdit::returnPressed, this, &LoginDialog::seConnecter);
    connect(btnOublie, &QPushButton::clicked, this, &LoginDialog::motDePasseOublie);
    connect(btnCreer, &QPushButton::clicked, this, &LoginDialog::creerCompte);
    connect(btnQuitter, &QPushButton::clicked, this, &QDialog::reject);
}

void LoginDialog::keyPressEvent(QKeyEvent *event)
{
    // Raccourci développeur caché : Ctrl+Maj+A ouvre directement l'application en Chef de caserne,
    // sans mot de passe. Aucun bouton, aucun texte à l'écran. Le Ctrl fait que ça marche même quand
    // le curseur est dans le champ email ou mot de passe, sans jamais taper de lettre dedans par erreur.
    if (event->key() == Qt::Key_A && event->modifiers() == (Qt::ControlModifier | Qt::ShiftModifier)) {
        if (Employe::connexionDev(session_)) {
            accept();
            return;
        }
    }
    QDialog::keyPressEvent(event);
}

void LoginDialog::seConnecter()
{
    const QString email = leEmail_->text().trimmed();
    const QString mdp = leMdp_->text();

    if (email.isEmpty() || mdp.isEmpty()) {
        QMessageBox::warning(this, "Connexion", "Saisissez votre email et votre mot de passe.");
        return;
    }
    if (!Employe::emailValide(email)) {
        QMessageBox::warning(this, "Connexion", "L'email doit avoir la forme nom@email.com.");
        return;
    }

    SessionEmploye s;
    if (!Employe::authentifier(email, mdp, s)) {
        leMdp_->clear();
        leMdp_->setFocus();
        if (++echecs_ >= kMaxEchecs) {
            QMessageBox::critical(this, "Connexion", "Trop de tentatives échouées. L'application va se fermer.");
            reject();
            return;
        }
        QMessageBox::warning(this, "Connexion refusée",
                             Employe::derniereErreur() + QString("\n\nTentative %1 sur %2.").arg(echecs_).arg(kMaxEchecs));
        return;
    }

    // Chaque utilisateur doit avoir SA question secrète (utilisée si le mot de passe est oublié)
    if (s.sansQuestion && !choisirQuestionSecrete(s.id)) {
        leMdp_->clear();
        return;
    }
    session_ = s;
    accept();
}

// « Mot de passe oublié ? » : l'utilisateur répond à sa question secrète (3 essais), puis choisit un nouveau mot de passe.
void LoginDialog::motDePasseOublie()
{
    bool ok = false;
    const QString email = QInputDialog::getText(this, "Mot de passe oublié",
                                                "Saisissez l'email de votre compte :", QLineEdit::Normal, leEmail_->text().trimmed(), &ok).trimmed();
    if (!ok) return;
    if (!Employe::emailValide(email)) {
        QMessageBox::warning(this, "Mot de passe oublié", "L'email doit avoir la forme nom@email.com.");
        return;
    }
    const QString question = Employe::questionSecrete(email);
    if (question.isEmpty()) {
        QMessageBox::warning(this, "Mot de passe oublié", Employe::derniereErreur());
        return;
    }

    QDialog d(this);
    d.setWindowTitle("Mot de passe oublié");
    d.setMinimumWidth(450);
    auto *v = new QVBoxLayout(&d);
    v->setSpacing(10);

    auto *lblQuestion = new QLabel("Question secrète :<br><b>" + question.toHtmlEscaped() + "</b>", &d);
    lblQuestion->setTextFormat(Qt::RichText);
    lblQuestion->setWordWrap(true);
    v->addWidget(lblQuestion);

    auto *leReponse = new QLineEdit(&d);
    leReponse->setPlaceholderText("Votre réponse");
    auto *leNouveau = new QLineEdit(&d);
    leNouveau->setPlaceholderText("Nouveau mot de passe (4 caractères minimum)");
    leNouveau->setEchoMode(QLineEdit::Password);
    auto *leConfirm = new QLineEdit(&d);
    leConfirm->setPlaceholderText("Confirmer le nouveau mot de passe");
    leConfirm->setEchoMode(QLineEdit::Password);
    for (QLineEdit *e : {leReponse, leNouveau, leConfirm}) v->addWidget(e);

    auto *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    btns->button(QDialogButtonBox::Ok)->setText("Valider");
    btns->button(QDialogButtonBox::Cancel)->setText("Annuler");
    v->addWidget(btns);
    connect(btns, &QDialogButtonBox::rejected, &d, &QDialog::reject);

    int essais = 0;
    connect(btns, &QDialogButtonBox::accepted, &d, [&] {
        if (leReponse->text().trimmed().isEmpty()) {
            QMessageBox::warning(&d, "Mot de passe oublié", "Saisissez la réponse à votre question secrète.");
            return;
        }
        if (leNouveau->text().length() < 4) {
            QMessageBox::warning(&d, "Mot de passe oublié", "Le mot de passe doit contenir au moins 4 caractères.");
            return;
        }
        if (leNouveau->text() != leConfirm->text()) {
            QMessageBox::warning(&d, "Mot de passe oublié", "Les deux mots de passe sont différents.");
            return;
        }
        if (!Employe::reinitialiserMotDePasse(email, leReponse->text(), leNouveau->text())) {
            if (++essais >= 3) {
                QMessageBox::critical(&d, "Mot de passe oublié", "Trop de réponses incorrectes. Réessayez plus tard.");
                d.reject();
                return;
            }
            QMessageBox::warning(&d, "Mot de passe oublié",
                                 Employe::derniereErreur() + QString("\n\nEssai %1 sur 3.").arg(essais));
            leReponse->clear();
            return;
        }
        d.accept();
    });

    if (d.exec() != QDialog::Accepted) return;

    leEmail_->setText(email);
    leMdp_->clear();
    leMdp_->setFocus();
    QMessageBox::information(this, "Mot de passe oublié", "Votre mot de passe a été modifié. Vous pouvez vous connecter.");
}

// « Créer un compte » : un nouvel utilisateur s'inscrit (mot de passe + question secrète pour le mot de passe oublié)
void LoginDialog::creerCompte()
{
    QDialog d(this);
    d.setWindowTitle("Créer un compte");
    d.setMinimumWidth(450);
    auto *v = new QVBoxLayout(&d);
    v->setSpacing(10);

    auto *leNom = new QLineEdit(&d);
    leNom->setPlaceholderText("Nom");
    auto *lePrenom = new QLineEdit(&d);
    lePrenom->setPlaceholderText("Prénom");
    auto *leMail = new QLineEdit(&d);
    leMail->setPlaceholderText("Email");
    auto *leTel = new QLineEdit(&d);
    leTel->setPlaceholderText("Téléphone (chiffres)");
    leTel->setValidator(new QRegularExpressionValidator(QRegularExpression("^[0-9 ]*$"), &d));
    leTel->setMaxLength(20);
    auto *spAge = new QSpinBox(&d);
    spAge->setRange(18, 70);
    spAge->setValue(30);
    spAge->setPrefix("Âge : ");
    auto *leMdp1 = new QLineEdit(&d);
    leMdp1->setPlaceholderText("Mot de passe (4 caractères minimum)");
    leMdp1->setEchoMode(QLineEdit::Password);
    auto *leMdp2 = new QLineEdit(&d);
    leMdp2->setPlaceholderText("Confirmer le mot de passe");
    leMdp2->setEchoMode(QLineEdit::Password);
    auto *lblInfo = new QLabel("Choisissez une question secrète : elle servira si vous oubliez votre mot de passe.", &d);
    lblInfo->setWordWrap(true);
    auto *cmbQuestion = new QComboBox(&d);
    cmbQuestion->addItems(Employe::questionsSecretes());
    auto *leReponse = new QLineEdit(&d);
    leReponse->setPlaceholderText("Réponse à la question secrète");

    const QList<QWidget *> champs = {leNom, lePrenom, leMail, leTel, spAge, leMdp1, leMdp2, lblInfo, cmbQuestion, leReponse};
    for (QWidget *w : champs) v->addWidget(w);

    auto *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    btns->button(QDialogButtonBox::Ok)->setText("Créer le compte");
    btns->button(QDialogButtonBox::Cancel)->setText("Annuler");
    v->addWidget(btns);
    connect(btns, &QDialogButtonBox::rejected, &d, &QDialog::reject);

    bool premierCompte = false, compteActive = false;
    connect(btns, &QDialogButtonBox::accepted, &d, [&] {
        auto refuser = [&](const QString &message) { QMessageBox::warning(&d, "Créer un compte", message); };
        if (!Employe::nomValide(leNom->text()))       { refuser("Nom invalide (lettres uniquement, 2 à 40 caractères)."); return; }
        if (!Employe::nomValide(lePrenom->text()))    { refuser("Prénom invalide (lettres uniquement, 2 à 40 caractères)."); return; }
        if (!Employe::emailValide(leMail->text()))    { refuser("L'email doit avoir la forme nom@email.com."); return; }
        if (!Employe::telephoneValide(leTel->text())) { refuser("Le téléphone doit contenir uniquement des chiffres (8 à 15)."); return; }
        if (leMdp1->text().length() < 4)              { refuser("Le mot de passe doit contenir au moins 4 caractères."); return; }
        if (leMdp1->text() != leMdp2->text())         { refuser("Les deux mots de passe sont différents."); return; }
        if (leReponse->text().trimmed().length() < 2) { refuser("Saisissez la réponse à votre question secrète."); return; }

        premierCompte = Employe::aucunEmploye();
        Employe e;
        e.nom = leNom->text().trimmed();
        e.prenom = lePrenom->text().trimmed();
        e.email = leMail->text().trimmed().toLower();
        e.telephone = leTel->text().trimmed();
        e.age = spAge->value();
        if (!Employe::creerCompte(e, leMdp1->text(), cmbQuestion->currentText(), leReponse->text(), &compteActive)) {
            refuser("Création impossible : " + Employe::derniereErreur());
            return;
        }
        d.accept();
    });

    if (d.exec() != QDialog::Accepted) return;

    leEmail_->setText(leMail->text().trimmed().toLower());
    leMdp_->clear();
    leMdp_->setFocus();
    if (compteActive)
        QMessageBox::information(this, "Compte activé",
                                 "Votre compte est activé avec le poste attribué par le chef de caserne. Vous pouvez vous connecter.");
    else if (premierCompte)
        QMessageBox::information(this, "Compte créé",
                                 "Votre compte a été créé avec le poste « Chef de caserne » (premier compte) : vous avez accès à tous les modules.\n"
                                 "Connectez-vous, puis ajoutez les autres employés dans le module Employés.");
    else
        QMessageBox::information(this, "Compte créé",
                                 "Votre compte a été créé. Vous pouvez vous connecter.\n\n"
                                 "Votre poste est « Pompier » : vous avez accès à la gestion des matériels.\nUn chef de caserne peut vous attribuer un autre poste.");
}

// Première connexion d'un compte sans question secrète : l'utilisateur en choisit une et y répond (obligatoire)
bool LoginDialog::choisirQuestionSecrete(const QString &id)
{
    QDialog d(this);
    d.setWindowTitle("Question secrète");
    d.setMinimumWidth(450);
    auto *v = new QVBoxLayout(&d);
    v->setSpacing(10);

    auto *info = new QLabel("Pour protéger votre compte, choisissez une question secrète. "
                            "Vous devrez y répondre si vous oubliez votre mot de passe : "
                            "seul vous devez connaître la réponse.", &d);
    info->setWordWrap(true);
    auto *cmbQuestion = new QComboBox(&d);
    cmbQuestion->addItems(Employe::questionsSecretes());
    auto *leReponse = new QLineEdit(&d);
    leReponse->setPlaceholderText("Votre réponse");
    auto *leConfirm = new QLineEdit(&d);
    leConfirm->setPlaceholderText("Confirmer votre réponse");
    for (QWidget *w : QList<QWidget *>{info, cmbQuestion, leReponse, leConfirm}) v->addWidget(w);

    auto *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    btns->button(QDialogButtonBox::Ok)->setText("Enregistrer");
    btns->button(QDialogButtonBox::Cancel)->setText("Annuler");
    v->addWidget(btns);
    connect(btns, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    connect(btns, &QDialogButtonBox::accepted, &d, [&] {
        if (leReponse->text().trimmed().length() < 2) {
            QMessageBox::warning(&d, "Question secrète", "Saisissez la réponse à la question.");
            return;
        }
        if (leReponse->text().simplified().toLower() != leConfirm->text().simplified().toLower()) {
            QMessageBox::warning(&d, "Question secrète", "Les deux réponses sont différentes.");
            return;
        }
        if (!Employe::definirQuestionSecrete(id, cmbQuestion->currentText(), leReponse->text())) {
            QMessageBox::critical(&d, "Erreur", "Enregistrement impossible : " + Employe::derniereErreur());
            return;
        }
        d.accept();
    });
    return d.exec() == QDialog::Accepted;
}
