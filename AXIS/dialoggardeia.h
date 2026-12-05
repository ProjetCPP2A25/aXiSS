#pragma once

#include "agentgardeia.h"
#include <QDialog>

class QLabel;
class QTableWidget;
class QPushButton;
class QTextEdit;
class QProgressBar;

// ============================================================================
// Boîte de dialogue pour la génération de garde avec l'agent IA
// Présentation de la proposition, explications IA, validation & confirmation
// ============================================================================
class DialogGardeIA : public QDialog
{
    Q_OBJECT

public:
    explicit DialogGardeIA(QWidget *parent = nullptr);

    // Déclenche l'analyse et la proposition
    void executerAnalyse();

    // Résultat après confirmation
    QString idGardeCreee() const { return m_idCreee; }

private slots:
    void onConfirmer();
    void onAnnuler();
    void onRegenerer();

private:
    void creerInterface();
    void afficherProposition(const PropositionGardeIA &prop);

    PropositionGardeIA m_proposition;
    QString m_idCreee;

    QLabel *m_lblPeriode = nullptr;
    QLabel *m_lblHoraires = nullptr;
    QLabel *m_lblEffectif = nullptr;
    QTextEdit *m_txtExplication = nullptr;
    QTableWidget *m_tblEmployes = nullptr;
    QLabel *m_lblStatut = nullptr;
    QProgressBar *m_progBar = nullptr;

    QPushButton *m_btnConfirmer = nullptr;
    QPushButton *m_btnRegenerer = nullptr;
    QPushButton *m_btnAnnuler = nullptr;
};
