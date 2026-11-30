#pragma once

#include "garde.h"
#include "employe.h"
#include <QString>
#include <QVector>
#include <QDate>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonArray>

// ============================================================================
// Structure de proposition d'une garde générée par l'agent IA
// ============================================================================
struct PropositionGardeIA
{
    bool valide = false;
    QString messageErreur;
    QString explicationIA;

    QDate date;
    QString type;              // "Jour" ou "Nuit"
    QString heureDebut;        // "07:00" ou "19:00"
    QString heureFin;          // "19:00" ou "07:00"
    int effectifRequis = 0;

    QVector<Employe> employesRecommandes;
};

// ============================================================================
// Agent IA d'analyse et de génération automatique de tours de garde
// ============================================================================
class AgentGardeIA
{
public:
    // Génère une proposition complète après analyse de la base de données
    static PropositionGardeIA genererProposition();

    // Valide strictement les règles métier et l'état actuel de la base
    static bool validerProposition(const PropositionGardeIA &prop, QString &erreur);

    // Enregistre la garde dans GARDE et les affectations dans AFFECTE (avec revérification atomique)
    static bool enregistrerProposition(const PropositionGardeIA &prop, QString &idGardeGeneree, QString &erreur);

    // Utilitaires de conflits
    static bool employeEnConflit(int idEmploye, const QDate &dateGarde, const QString &type,
                                 const QString &heureDebut, const QString &heureFin, QString *details = nullptr);

    static bool periodeDejaPlanifiee(const QDate &dateGarde, const QString &type);

private:
    // Détermination de la prochaine période disponible (Jour ou Nuit)
    static void determinerProchainePeriode(QDate &dateProposee, QString &typePropose,
                                          QString &hDebut, QString &hFin);

    // Filtrage et classement des employés disponibles
    static QVector<Employe> selectionnerEmployes(const QDate &dateGarde, const QString &type,
                                                 const QString &hDebut, const QString &hFin,
                                                 int effectifCible, QString &explication);

    // Calcul de l'intervalle temporel complet pour les comparaisons (gère le passage à minuit)
    static QPair<QDateTime, QDateTime> intervalleGarde(const QDate &d, const QString &type,
                                                      const QString &hDeb, const QString &hFin);
};
