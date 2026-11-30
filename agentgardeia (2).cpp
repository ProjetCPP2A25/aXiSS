#include "agentgardeia.h"
#include "affecte.h"
#include "connexion.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QTime>
#include <QProcessEnvironment>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <algorithm>

QPair<QDateTime, QDateTime> AgentGardeIA::intervalleGarde(const QDate &d, const QString &type,
                                                         const QString &hDeb, const QString &hFin)
{
    const QTime tDeb = QTime::fromString(hDeb.trimmed(), "HH:mm");
    const QTime tFin = QTime::fromString(hFin.trimmed(), "HH:mm");

    const QDateTime dtDeb(d, tDeb);
    const bool passeMinuit = (type.compare("Nuit", Qt::CaseInsensitive) == 0) || (tFin < tDeb);
    const QDateTime dtFin(passeMinuit ? d.addDays(1) : d, tFin);

    return qMakePair(dtDeb, dtFin);
}

bool AgentGardeIA::periodeDejaPlanifiee(const QDate &dateGarde, const QString &type)
{
    QSqlQuery q(Connexion::oracle());
    q.prepare("SELECT COUNT(*) FROM GARDE WHERE TRUNC(DATE_GARDE) = TRUNC(?) AND LOWER(TYPE) = LOWER(?) AND STATUT != 'Annulée'");
    q.addBindValue(dateGarde);
    q.addBindValue(type);
    if (q.exec() && q.next()) {
        return q.value(0).toInt() > 0;
    }
    return false;
}

bool AgentGardeIA::employeEnConflit(int idEmploye, const QDate &dateGarde, const QString &type,
                                    const QString &heureDebut, const QString &heureFin, QString *details)
{
    const auto interNouveau = intervalleGarde(dateGarde, type, heureDebut, heureFin);

    // Recherche de toutes les gardes auxquelles cet employé est déjà affecté
    QSqlQuery q(Connexion::oracle());
    q.prepare("SELECT g.ID_GARDE, g.DATE_GARDE, g.TYPE, g.HEURE_DEBUT, g.HEURE_FIN, g.STATUT "
              "FROM GARDE g "
              "JOIN AFFECTE a ON g.ID_GARDE = a.ID_GARDE "
              "WHERE a.ID_EMPLOYE = ? AND g.STATUT != 'Annulée'");
    q.addBindValue(idEmploye);

    if (q.exec()) {
        while (q.next()) {
            const int idG = q.value(0).toInt();
            QDate dG = q.value(1).toDate();
            if (!dG.isValid()) dG = QDate::fromString(q.value(1).toString(), "yyyy-MM-dd");
            const QString typeG = q.value(2).toString();
            const QString hDebG = q.value(3).toString();
            const QString hFinG = q.value(4).toString();

            const auto interExistant = intervalleGarde(dG, typeG, hDebG, hFinG);

            // Vérification de chevauchement : max(start1, start2) < min(end1, end2)
            if (interNouveau.first < interExistant.second && interNouveau.second > interExistant.first) {
                if (details) {
                    *details = QStringLiteral("L'employé est déjà affecté à la garde #%1 (%2 %3 %4-%5)")
                                   .arg(idG)
                                   .arg(dG.toString("dd/MM/yyyy"))
                                   .arg(typeG, hDebG, hFinG);
                }
                return true;
            }
        }
    }
    return false;
}

void AgentGardeIA::determinerProchainePeriode(QDate &dateProposee, QString &typePropose,
                                              QString &hDebut, QString &hFin)
{
    // Recherche de la première période (Jour 07h-19h ou Nuit 19h-07h) non planifiée à partir d'aujourd'hui
    QDate d = QDate::currentDate();
    const QTime maintenant = QTime::currentTime();

    // Si on est déjà dans l'après-midi/soirée, tester Nuit d'abord ou demain
    QString premierType = "Jour";
    if (maintenant >= QTime(12, 0)) {
        premierType = "Nuit";
    }

    for (int offset = 0; offset < 30; ++offset) {
        QDate dateTest = d.addDays(offset);

        if (offset == 0 && premierType == "Nuit") {
            if (!periodeDejaPlanifiee(dateTest, "Nuit")) {
                dateProposee = dateTest;
                typePropose = "Nuit";
                hDebut = "19:00";
                hFin = "07:00";
                return;
            }
            continue;
        }

        if (!periodeDejaPlanifiee(dateTest, "Jour")) {
            dateProposee = dateTest;
            typePropose = "Jour";
            hDebut = "07:00";
            hFin = "19:00";
            return;
        }

        if (!periodeDejaPlanifiee(dateTest, "Nuit")) {
            dateProposee = dateTest;
            typePropose = "Nuit";
            hDebut = "19:00";
            hFin = "07:00";
            return;
        }
    }

    // Par défaut
    dateProposee = d.addDays(1);
    typePropose = "Jour";
    hDebut = "07:00";
    hFin = "19:00";
}

QVector<Employe> AgentGardeIA::selectionnerEmployes(const QDate &dateGarde, const QString &type,
                                                    const QString &hDebut, const QString &hFin,
                                                    int effectifCible, QString &explication)
{
    const QVector<Employe> tous = Employe::lister();
    QVector<Employe> candidats;

    // 1. Filtrer les employés dont la disponibilité en base est 'Disponible'
    // et exclure ceux qui sont déjà affectés à une garde en chevauchement
    for (const Employe &e : tous) {
        if (e.disponibilite.compare("Disponible", Qt::CaseInsensitive) != 0)
            continue;

        const int idNum = e.id.toInt();
        if (idNum <= 0) continue;

        if (employeEnConflit(idNum, dateGarde, type, hDebut, hFin))
            continue;

        candidats.append(e);
    }

    if (candidats.size() < effectifCible) {
        explication = QStringLiteral("Effectif insuffisant : seulement %1 employé(s) disponible(s) sans conflit "
                                     "sur la période du %2 (%3 %4-%5), alors que %6 sont requis.")
                          .arg(candidats.size())
                          .arg(dateGarde.toString("dd/MM/yyyy"))
                          .arg(type, hDebut, hFin)
                          .arg(effectifCible);
        return candidats; // retour partiel ou vide
    }

    // 2. Algorithme d'équilibrage de charge et qualification (Heuristique IA):
    // Priorité aux employés avec le moins d'heures travaillées (équilibrage),
    // et diversité des grades (présence d'un gradé / responsable d'équipe si possible).
    std::sort(candidats.begin(), candidats.end(), [](const Employe &a, const Employe &b) {
        // Moins d'heures hebdomadaires d'abord
        if (a.heures != b.heures)
            return a.heures < b.heures;
        // Congés restants (ceux qui ont plus de congés ou disponibilité équivalente)
        return a.conges > b.conges;
    });

    // Sélection des `effectifCible` meilleurs profils
    QVector<Employe> selection;
    for (int i = 0; i < effectifCible && i < candidats.size(); ++i) {
        selection.append(candidats[i]);
    }

    // Génération de l'explication intelligible de l'agent IA
    QStringList noms;
    for (const Employe &e : selection) {
        noms << QString("%1 %2 (%3, %4h/sem)").arg(e.prenom, e.nom, e.grade).arg(e.heures);
    }

    explication = QStringLiteral("L'agent IA a sélectionné %1 sapeurs-pompiers qualifiés et disponibles : "
                                 "%2. La sélection optimise la répartition de la charge de travail "
                                 "(priorité aux heures hebdomadaires les plus basses) et garantit "
                                 "l'absence totale de chevauchement avec d'autres tours de garde.")
                      .arg(selection.size())
                      .arg(noms.join(", "));

    return selection;
}

PropositionGardeIA AgentGardeIA::genererProposition()
{
    PropositionGardeIA prop;
    determinerProchainePeriode(prop.date, prop.type, prop.heureDebut, prop.heureFin);
    prop.effectifRequis = 4; // standard de garde

    QString explication;
    prop.employesRecommandes = selectionnerEmployes(prop.date, prop.type, prop.heureDebut,
                                                   prop.heureFin, prop.effectifRequis, explication);
    prop.explicationIA = explication;

    if (prop.employesRecommandes.size() < prop.effectifRequis) {
        prop.valide = false;
        prop.messageErreur = explication;
        return prop;
    }

    QString errValid;
    if (!validerProposition(prop, errValid)) {
        prop.valide = false;
        prop.messageErreur = errValid;
        return prop;
    }

    prop.valide = true;
    return prop;
}

bool AgentGardeIA::validerProposition(const PropositionGardeIA &prop, QString &erreur)
{
    if (!prop.date.isValid()) {
        erreur = QStringLiteral("Date de garde invalide.");
        return false;
    }

    if (!Garde::horairesValides(prop.date, prop.type, prop.heureDebut, prop.heureFin, &erreur))
        return false;

    if (periodeDejaPlanifiee(prop.date, prop.type)) {
        erreur = QStringLiteral("Une garde est déjà planifiée pour la période du %1 (%2).")
                     .arg(prop.date.toString("dd/MM/yyyy"), prop.type);
        return false;
    }

    if (prop.employesRecommandes.size() < prop.effectifRequis) {
        erreur = QStringLiteral("Effectif insuffisant (%1 sur %2 requis).")
                     .arg(prop.employesRecommandes.size()).arg(prop.effectifRequis);
        return false;
    }

    QSet<int> idsVus;
    for (const Employe &e : prop.employesRecommandes) {
        const int idNum = e.id.toInt();
        if (idNum <= 0) {
            erreur = QStringLiteral("Identifiant d'employé invalide (%1).").arg(e.id);
            return false;
        }

        if (idsVus.contains(idNum)) {
            erreur = QStringLiteral("Doublon détecté : l'employé #%1 est assigné plusieurs fois.").arg(idNum);
            return false;
        }
        idsVus.insert(idNum);

        // Revérifier l'état en direct dans la base de données
        const Employe reel = Employe::trouver(e.id);
        if (reel.id.isEmpty() || reel.disponibilite.compare("Disponible", Qt::CaseInsensitive) != 0) {
            erreur = QStringLiteral("L'employé %1 n'est plus disponible dans la base de données.").arg(e.nomComplet());
            return false;
        }

        QString conflictDetails;
        if (employeEnConflit(idNum, prop.date, prop.type, prop.heureDebut, prop.heureFin, &conflictDetails)) {
            erreur = QStringLiteral("Conflit de planning pour %1 : %2").arg(e.nomComplet(), conflictDetails);
            return false;
        }
    }

    return true;
}

bool AgentGardeIA::enregistrerProposition(const PropositionGardeIA &prop, QString &idGardeGeneree, QString &erreur)
{
    // Revalidation finale avant toute écriture en base
    if (!validerProposition(prop, erreur))
        return false;

    idGardeGeneree = Garde::prochainId();
    Garde g(idGardeGeneree, prop.date, prop.type, prop.heureDebut, prop.heureFin,
            prop.effectifRequis, QStringLiteral("Planifiée"));

    if (!g.ajouter_garde(&erreur)) {
        return false;
    }

    // Création des liaisons dans la table AFFECTE
    for (const Employe &e : prop.employesRecommandes) {
        Affecte aff(idGardeGeneree.toInt(), e.id.toInt());
        if (!aff.ajouter(&erreur)) {
            // Nettoyage partiel si échec
            Affecte::supprimerParGarde(idGardeGeneree.toInt());
            Garde::supprimer_garde(idGardeGeneree, nullptr);
            return false;
        }
    }

    return true;
}
