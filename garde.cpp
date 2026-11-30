#include "garde.h"
#include "connexion.h"
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>
#include <QSqlQueryModel>
#include <QRegularExpression>
#include <QTime>
#include <QDateTime>

// Table Oracle GARDE (DDL : ID_GARDE, DATE_GARDE, TYPE, HEURE_DEBUT, HEURE_FIN, EFFECTIF, STATUT).
static const char *kColsGarde =
    "ID_GARDE,DATE_GARDE,TYPE,HEURE_DEBUT,HEURE_FIN,EFFECTIF,STATUT";

static QString s_erreur;

// Traduit les erreurs Oracle les plus fréquentes en message compréhensible (identique à employe.cpp)
static QString messageSql(const QSqlQuery &q)
{
    const QString t = q.lastError().text();
    if (t.contains("ORA-02292"))
        return "cette garde est utilisée ailleurs (par exemple dans des affectations ou interventions).";
    if (t.contains("ORA-00001"))
        return "cette valeur existe déjà (identifiant de garde en double).";
    if (t.contains("ORA-02290"))
        return "une valeur est refusée par une contrainte de la base (type, statut ou effectif).";
    if (t.contains("ORA-12899"))
        return "une valeur est trop longue pour sa colonne.";
    if (t.contains("ORA-01843") || t.contains("ORA-01861"))
        return "format de date invalide.";
    return t;
}

static bool lancer(QSqlQuery &q)
{
    if (q.exec()) return true;
    s_erreur = messageSql(q);
    return false;
}

static Garde depuis(const QSqlQuery &q)
{
    Garde g;
    g.id = q.value(0).toString();

    QVariant d = q.value(1);
    if (d.typeId() == QMetaType::QDate)
        g.date = d.toDate();
    else if (d.typeId() == QMetaType::QDateTime)
        g.date = d.toDateTime().date();
    else {
        g.date = d.toDate();
        if (!g.date.isValid())
            g.date = QDate::fromString(d.toString().left(10), Qt::ISODate);
        if (!g.date.isValid())
            g.date = QDate::fromString(d.toString(), "dd/MM/yyyy");
        if (!g.date.isValid())
            g.date = QDate::fromString(d.toString(), "yyyy-MM-dd");
    }

    g.type = q.value(2).toString();
    g.heureDebut = q.value(3).toString();
    g.heureFin = q.value(4).toString();
    g.effectif = q.value(5).toInt();
    g.statut = q.value(6).toString();
    return g;
}

QString Garde::derniereErreur() { return s_erreur; }

// ============================================================================
// CONSTRUCTEURS
// ============================================================================
Garde::Garde()
    : id(QString()), date(QDate::currentDate()), type(QStringLiteral("Jour")),
      heureDebut(QStringLiteral("07:00")), heureFin(QStringLiteral("19:00")),
      effectif(4), statut(QStringLiteral("Planifiée"))
{
}

Garde::Garde(const QString &id, const QDate &date, const QString &type,
             const QString &heureDebut, const QString &heureFin,
             int effectif, const QString &statut)
    : id(id), date(date), type(type),
      heureDebut(heureDebut), heureFin(heureFin),
      effectif(effectif), statut(statut)
{
}

// Identifiant généré (séquence Oracle SEQ_GARDE ou MAX(ID_GARDE)+1)
QString Garde::prochainId()
{
    QSqlQuery q(Connexion::oracle());
    if (q.exec("SELECT SEQ_GARDE.NEXTVAL FROM DUAL") && q.next()) {
        int v = q.value(0).toInt();
        if (v > 0) return QString::number(v);
    }

    if (q.exec("SELECT COALESCE(MAX(ID_GARDE), 0) + 1 FROM GARDE") && q.next()) {
        return q.value(0).toString();
    }
    s_erreur = q.lastError().text();
    return QStringLiteral("1");
}

// ------------------------------------------------------------------ CREATE
bool Garde::ajouter()
{
    QString err;
    if (!horairesValides(date, type, heureDebut, heureFin, &err)) {
        s_erreur = err;
        return false;
    }

    if (id.isEmpty()) id = prochainId();
    if (id.isEmpty()) return false;

    QSqlQuery q(Connexion::oracle());
    q.prepare(QString(
        "INSERT INTO GARDE(%1) VALUES(?, ?, ?, ?, ?, ?, ?)"
    ).arg(kColsGarde));

    q.addBindValue(id.toInt());
    q.addBindValue(date.isValid() ? date : QDate::currentDate());
    q.addBindValue(type);
    q.addBindValue(heureDebut);
    q.addBindValue(heureFin);
    q.addBindValue(effectif);
    q.addBindValue(statut);

    return lancer(q);
}

bool Garde::ajouter_garde(QString *err)
{
    QString errHoraires;
    if (!horairesValides(date, type, heureDebut, heureFin, &errHoraires)) {
        s_erreur = errHoraires;
        if (err) *err = errHoraires;
        return false;
    }

    if (id.isEmpty()) id = prochainId();
    if (id.isEmpty()) {
        if (err) *err = QStringLiteral("Impossible de générer un ID");
        return false;
    }

    QSqlQuery q(Connexion::oracle());
    q.prepare(QString(
        "INSERT INTO GARDE(%1) VALUES(?, ?, ?, ?, ?, ?, ?)"
    ).arg(kColsGarde));

    q.addBindValue(id.toInt());
    q.addBindValue(date.isValid() ? date : QDate::currentDate());
    q.addBindValue(type);
    q.addBindValue(heureDebut);
    q.addBindValue(heureFin);
    q.addBindValue(effectif);
    q.addBindValue(statut);

    if (!lancer(q)) {
        if (err) *err = s_erreur;
        return false;
    }
    return true;
}

// ------------------------------------------------------------------ UPDATE
bool Garde::modifier() const
{
    QString cleanId = id;
    cleanId.remove('#');
    cleanId = cleanId.trimmed();

    QString hD = heureDebut.trimmed();
    if (hD.length() > 5) hD = hD.left(5);
    QString hF = heureFin.trimmed();
    if (hF.length() > 5) hF = hF.left(5);

    QString err;
    if (!horairesValides(date, type, hD, hF, &err)) {
        s_erreur = err;
        return false;
    }

    const QDate dt = date.isValid() ? date : QDate::currentDate();

    QSqlQuery q(Connexion::oracle());
    q.prepare("UPDATE GARDE SET "
              "DATE_GARDE=TO_DATE(?, 'YYYY-MM-DD'), TYPE=?, HEURE_DEBUT=?, HEURE_FIN=?, "
              "EFFECTIF=?, STATUT=? "
              "WHERE ID_GARDE=?");

    q.addBindValue(dt.toString("yyyy-MM-dd"));
    q.addBindValue(type);
    q.addBindValue(hD);
    q.addBindValue(hF);
    q.addBindValue(effectif);
    q.addBindValue(statut);
    q.addBindValue(cleanId.toInt());

    return lancer(q) && q.numRowsAffected() > 0;
}

bool Garde::modifier_garde(QString *err)
{
    QString cleanId = id;
    cleanId.remove('#');
    cleanId = cleanId.trimmed();

    QString hD = heureDebut.trimmed();
    if (hD.length() > 5) hD = hD.left(5);
    QString hF = heureFin.trimmed();
    if (hF.length() > 5) hF = hF.left(5);

    QString errHoraires;
    if (!horairesValides(date, type, hD, hF, &errHoraires)) {
        s_erreur = errHoraires;
        if (err) *err = errHoraires;
        return false;
    }

    const QDate dt = date.isValid() ? date : QDate::currentDate();

    QSqlQuery q(Connexion::oracle());
    q.prepare("UPDATE GARDE SET "
              "DATE_GARDE=TO_DATE(?, 'YYYY-MM-DD'), TYPE=?, HEURE_DEBUT=?, HEURE_FIN=?, "
              "EFFECTIF=?, STATUT=? "
              "WHERE ID_GARDE=?");

    q.addBindValue(dt.toString("yyyy-MM-dd"));
    q.addBindValue(type);
    q.addBindValue(hD);
    q.addBindValue(hF);
    q.addBindValue(effectif);
    q.addBindValue(statut);
    q.addBindValue(cleanId.toInt());

    if (!lancer(q)) {
        if (err) *err = s_erreur;
        return false;
    }
    return true;
}

// ------------------------------------------------------------------ DELETE & ARCHIVE
bool Garde::verifierDependances(const QString &id, int &nbInterventions, int &nbAffectations, QString *err)
{
    nbInterventions = 0;
    nbAffectations = 0;
    QString cleanId = id;
    cleanId.remove('#');
    cleanId = cleanId.trimmed();
    int numId = cleanId.toInt();

    // Vérifier les interventions rattachées à cette garde
    QSqlQuery qInt(Connexion::oracle());
    qInt.prepare("SELECT COUNT(*) FROM INTERVENTION WHERE ID_GARDE = ?");
    qInt.addBindValue(numId);
    if (qInt.exec() && qInt.next()) {
        nbInterventions = qInt.value(0).toInt();
    } else if (err && qInt.lastError().isValid()) {
        *err = qInt.lastError().text();
    }

    // Vérifier les affectations d'employés à cette garde
    QSqlQuery qAff(Connexion::oracle());
    qAff.prepare("SELECT COUNT(*) FROM AFFECTE WHERE ID_GARDE = ?");
    qAff.addBindValue(numId);
    if (qAff.exec() && qAff.next()) {
        nbAffectations = qAff.value(0).toInt();
    } else if (err && qAff.lastError().isValid()) {
        *err = qAff.lastError().text();
    }

    return true;
}

bool Garde::archiver_garde(const QString &id, QString *err)
{
    QString cleanId = id;
    cleanId.remove('#');
    cleanId = cleanId.trimmed();
    int numId = cleanId.toInt();

    QSqlQuery q(Connexion::oracle());
    q.prepare("UPDATE GARDE SET STATUT = 'Archivée' WHERE ID_GARDE = ?");
    q.addBindValue(numId);
    if (!q.exec()) {
        const QString errTxt = q.lastError().text();
        // Si la contrainte CHECK n'accepte pas 'Archivée', repli transparent sur 'Annulée'
        if (errTxt.contains("ORA-02290")) {
            QSqlQuery qFallback(Connexion::oracle());
            qFallback.prepare("UPDATE GARDE SET STATUT = 'Annulée' WHERE ID_GARDE = ?");
            qFallback.addBindValue(numId);
            if (!lancer(qFallback)) {
                if (err) *err = s_erreur;
                return false;
            }
            return true;
        }
        s_erreur = messageSql(q);
        if (err) *err = s_erreur;
        return false;
    }
    return true;
}

bool Garde::supprimerAvecInterventions(const QString &id, QString *err)
{
    QString cleanId = id;
    cleanId.remove('#');
    cleanId = cleanId.trimmed();
    int numId = cleanId.toInt();

    // 1) Supprimer les liaisons dans AFFECTE
    QSqlQuery qAff(Connexion::oracle());
    qAff.prepare("DELETE FROM AFFECTE WHERE ID_GARDE = ?");
    qAff.addBindValue(numId);
    qAff.exec();

    // 2) Supprimer les interventions liées
    QSqlQuery qInt(Connexion::oracle());
    qInt.prepare("DELETE FROM INTERVENTION WHERE ID_GARDE = ?");
    qInt.addBindValue(numId);
    if (!qInt.exec()) {
        s_erreur = "Impossible de supprimer les interventions liées :\n" + qInt.lastError().text();
        if (err) *err = s_erreur;
        return false;
    }

    // 3) Supprimer la garde
    QSqlQuery qGrd(Connexion::oracle());
    qGrd.prepare("DELETE FROM GARDE WHERE ID_GARDE = ?");
    qGrd.addBindValue(numId);
    if (!lancer(qGrd)) {
        if (err) *err = s_erreur;
        return false;
    }

    return true;
}

bool Garde::supprimer(const QString &id)
{
    QString err;
    return supprimer_garde(id, &err);
}

bool Garde::supprimer_garde(const QString &id, QString *err)
{
    QString cleanId = id;
    cleanId.remove('#');
    cleanId = cleanId.trimmed();
    int numId = cleanId.toInt();

    int nbInterventions = 0;
    int nbAffectations = 0;
    verifierDependances(cleanId, nbInterventions, nbAffectations);

    // Si des interventions historiques sont rattachées, interdire la suppression pour préserver l'historique
    if (nbInterventions > 0) {
        const QString msg = QStringLiteral(
            "Cette garde est liée à %1 intervention(s) historique(s). "
            "Pour préserver le registre opérationnel, elle ne peut pas être supprimée définitivement. "
            "Veuillez l'archiver.")
            .arg(nbInterventions);
        s_erreur = msg;
        if (err) *err = msg;
        return false;
    }

    // Si des affectations d'employés existent sans intervention, libérer proprement les affectations
    if (nbAffectations > 0) {
        QSqlQuery qAff(Connexion::oracle());
        qAff.prepare("DELETE FROM AFFECTE WHERE ID_GARDE = ?");
        qAff.addBindValue(numId);
        if (!qAff.exec()) {
            s_erreur = qAff.lastError().text();
            if (err) *err = s_erreur;
            return false;
        }
    }

    QSqlQuery q(Connexion::oracle());
    q.prepare("DELETE FROM GARDE WHERE ID_GARDE = ?");
    q.addBindValue(numId);

    if (!lancer(q)) {
        if (err) *err = s_erreur;
        return false;
    }
    return true;
}

// ------------------------------------------------------------------ READ
Garde Garde::trouver(const QString &id)
{
    QString cleanId = id;
    cleanId.remove('#');
    cleanId = cleanId.trimmed();
    int numId = cleanId.toInt();

    QSqlQuery q(Connexion::oracle());
    q.prepare("SELECT ID_GARDE, TO_CHAR(DATE_GARDE, 'YYYY-MM-DD'), TYPE, HEURE_DEBUT, HEURE_FIN, EFFECTIF, STATUT "
              "FROM GARDE WHERE ID_GARDE = ?");
    q.addBindValue(numId);
    if (q.exec() && q.next()) {
        return depuis(q);
    }

    // Repli requête directe sans bind si nécessaire
    if (numId > 0 && q.exec(QString("SELECT ID_GARDE, TO_CHAR(DATE_GARDE, 'YYYY-MM-DD'), TYPE, HEURE_DEBUT, HEURE_FIN, EFFECTIF, STATUT FROM GARDE WHERE ID_GARDE = %1").arg(numId)) && q.next()) {
        return depuis(q);
    }

    return Garde();
}

QVector<Garde> Garde::lister()
{
    QSqlQuery q(Connexion::oracle());
    q.exec(QString("SELECT %1 FROM GARDE ORDER BY ID_GARDE ASC").arg(kColsGarde));
    QVector<Garde> r;
    while (q.next()) r.append(depuis(q));
    return r;
}

QSqlQueryModel* Garde::afficher_garde(QString *err)
{
    QSqlQueryModel *model = new QSqlQueryModel();
    model->setQuery(
        QString("SELECT %1 FROM GARDE ORDER BY ID_GARDE ASC").arg(kColsGarde),
        Connexion::oracle()
    );

    if (model->lastError().isValid()) {
        s_erreur = model->lastError().text();
        if (err) *err = s_erreur;
        delete model;
        return nullptr;
    }

    // En-têtes lisibles pour la vue
    model->setHeaderData(0, Qt::Horizontal, "ID");
    model->setHeaderData(1, Qt::Horizontal, "Date");
    model->setHeaderData(2, Qt::Horizontal, "Type");
    model->setHeaderData(3, Qt::Horizontal, "Heure début");
    model->setHeaderData(4, Qt::Horizontal, "Heure fin");
    model->setHeaderData(5, Qt::Horizontal, "Effectif");
    model->setHeaderData(6, Qt::Horizontal, "Statut");

    return model;
}

// ------------------------------------------------------------------ VALIDATIONS
bool Garde::typeValide(const QString &type)
{
    return type.compare("Jour", Qt::CaseInsensitive) == 0 ||
           type.compare("Nuit", Qt::CaseInsensitive) == 0;
}

bool Garde::heureValide(const QString &heure)
{
    static const QRegularExpression re(R"(^([01]?[0-9]|2[0-3]):[0-5][0-9](:[0-5][0-9])?$)");
    return re.match(heure.trimmed()).hasMatch();
}

bool Garde::horairesValides(const QDate &dateGarde, const QString &type,
                            const QString &heureDebut, const QString &heureFin,
                            QString *messageErreur)
{
    if (!heureValide(heureDebut)) {
        if (messageErreur) *messageErreur = QStringLiteral("L'heure de début n'est pas au format valide HH:mm (ex: 07:00).");
        return false;
    }
    if (!heureValide(heureFin)) {
        if (messageErreur) *messageErreur = QStringLiteral("L'heure de fin n'est pas au format valide HH:mm (ex: 19:00).");
        return false;
    }

    QString hD = heureDebut.trimmed();
    if (hD.length() > 5) hD = hD.left(5);
    QString hF = heureFin.trimmed();
    if (hF.length() > 5) hF = hF.left(5);

    const QDate dtBase = dateGarde.isValid() ? dateGarde : QDate::currentDate();
    const QTime tDebut = QTime::fromString(hD, "HH:mm");
    const QTime tFin = QTime::fromString(hF, "HH:mm");

    if (!tDebut.isValid() || !tFin.isValid()) {
        if (messageErreur) *messageErreur = QStringLiteral("Heures spécifiées invalides.");
        return false;
    }

    const QDateTime dtDebut(dtBase, tDebut);
    // Pour une garde de type Nuit (ou si l'heure de fin est inférieure à l'heure de début),
    // la fin s'étend sur le jour suivant (ex: 19:00 -> 07:00 du lendemain)
    const bool passeMinuit = (type.compare("Nuit", Qt::CaseInsensitive) == 0) || (tFin < tDebut);
    const QDateTime dtFin(passeMinuit ? dtBase.addDays(1) : dtBase, tFin);

    if (dtFin < dtDebut) {
        if (messageErreur) *messageErreur = QStringLiteral("La date et heure de fin ne peuvent pas être antérieures à la date et heure de début.");
        return false;
    }

    if (dtFin == dtDebut) {
        if (messageErreur) *messageErreur = QStringLiteral("L'heure de fin doit être différente de l'heure de début (la durée de garde ne peut pas être nulle).");
        return false;
    }

    return true;
}

bool Garde::effectifValide(int effectif)
{
    return effectif >= 1 && effectif <= 50;
}

bool Garde::existe(const QString &id)
{
    QSqlQuery q(Connexion::oracle());
    q.prepare("SELECT COUNT(*) FROM GARDE WHERE ID_GARDE=?");
    q.addBindValue(id.toInt());
    q.exec();
    return q.next() && q.value(0).toInt() > 0;
}
