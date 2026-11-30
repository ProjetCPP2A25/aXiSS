#include "dialoggardeia.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QTableWidget>
#include <QHeaderView>
#include <QPushButton>
#include <QTextEdit>
#include <QProgressBar>
#include <QMessageBox>
#include <QApplication>

DialogGardeIA::DialogGardeIA(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("A.X.I.S — Génération intelligente de garde"));
    setMinimumSize(680, 560);
    setStyleSheet(QStringLiteral(
        "QDialog { background-color: #17191c; color: #ffffff; }"
        "QGroupBox { font-size: 13px; font-weight: bold; color: #ff3333; border: 1px solid #2b2f35; border-radius: 8px; margin-top: 14px; padding-top: 10px; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 4px; }"
        "QLabel { color: #e6e6e6; font-size: 12px; }"
        "QTableWidget { background-color: #14161a; border: 1px solid #2b2f35; border-radius: 6px; color: #ffffff; gridline-color: #2b2f35; }"
        "QHeaderView::section { background-color: #1c1f23; color: #aeb3b9; border: none; padding: 4px; font-weight: bold; }"
        "QTextEdit { background-color: #14161a; border: 1px solid #2b2f35; border-radius: 6px; color: #9df0b6; font-size: 12px; padding: 6px; }"
        "QPushButton { background-color: #1c1f23; border: 1px solid #2b2f35; border-radius: 6px; padding: 7px 16px; color: #ffffff; font-weight: 600; min-height: 24px; }"
        "QPushButton:hover { background-color: #2b2f35; }"
        "QPushButton#btnConfirmer { background-color: #ff0000; border: 1px solid #ff0000; }"
        "QPushButton#btnConfirmer:hover { background-color: #e00000; }"
        "QPushButton#btnConfirmer:disabled { background-color: #551111; color: #888888; border-color: #551111; }"
    ));

    creerInterface();
}

void DialogGardeIA::creerInterface()
{
    auto *layoutPrincipal = new QVBoxLayout(this);
    layoutPrincipal->setSpacing(12);
    layoutPrincipal->setContentsMargins(18, 16, 18, 16);

    // Titre d'en-tête
    auto *lblTitre = new QLabel(QStringLiteral("🤖 Agent IA — Planification automatique & Affectation"), this);
    lblTitre->setStyleSheet(QStringLiteral("font-size: 16px; font-weight: bold; color: #ffffff;"));
    layoutPrincipal->addWidget(lblTitre);

    // Barre de progression / statut d'analyse
    m_progBar = new QProgressBar(this);
    m_progBar->setRange(0, 0); // indicateur d'activité
    m_progBar->setFixedHeight(8);
    m_progBar->setTextVisible(false);
    m_progBar->setStyleSheet(QStringLiteral("QProgressBar { background-color: #14161a; border-radius: 4px; } QProgressBar::chunk { background-color: #ff0000; border-radius: 4px; }"));
    m_progBar->hide();
    layoutPrincipal->addWidget(m_progBar);

    m_lblStatut = new QLabel(this);
    m_lblStatut->setStyleSheet(QStringLiteral("font-style: italic; color: #ffaa00;"));
    layoutPrincipal->addWidget(m_lblStatut);

    // Groupe 1 : Détails de la garde proposée
    auto *grpGarde = new QGroupBox(QStringLiteral("1. Tour de garde proposé"), this);
    auto *formGarde = new QFormLayout(grpGarde);
    formGarde->setSpacing(8);

    m_lblPeriode = new QLabel(QStringLiteral("—"), grpGarde);
    m_lblHoraires = new QLabel(QStringLiteral("—"), grpGarde);
    m_lblEffectif = new QLabel(QStringLiteral("—"), grpGarde);

    m_lblPeriode->setStyleSheet(QStringLiteral("font-weight: bold; color: #ffffff;"));
    m_lblHoraires->setStyleSheet(QStringLiteral("font-weight: bold; color: #ff5555;"));
    m_lblEffectif->setStyleSheet(QStringLiteral("font-weight: bold; color: #ffffff;"));

    formGarde->addRow(QStringLiteral("Date & Type :"), m_lblPeriode);
    formGarde->addRow(QStringLiteral("Créneau horaire :"), m_lblHoraires);
    formGarde->addRow(QStringLiteral("Effectif cible :"), m_lblEffectif);
    layoutPrincipal->addWidget(grpGarde);

    // Groupe 2 : Sapeurs-pompiers recommandés
    auto *grpEquipe = new QGroupBox(QStringLiteral("2. Effectif sélectionné (analyse de disponibilité & charge)"), this);
    auto *layEquipe = new QVBoxLayout(grpEquipe);

    m_tblEmployes = new QTableWidget(this);
    m_tblEmployes->setColumnCount(5);
    m_tblEmployes->setHorizontalHeaderLabels({QStringLiteral("ID"), QStringLiteral("Nom complet"),
                                              QStringLiteral("Grade"), QStringLiteral("Poste"),
                                              QStringLiteral("Heures hebdo")});
    m_tblEmployes->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tblEmployes->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tblEmployes->verticalHeader()->hide();
    m_tblEmployes->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tblEmployes->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tblEmployes->setFixedHeight(140);
    layEquipe->addWidget(m_tblEmployes);
    layoutPrincipal->addWidget(grpEquipe);

    // Groupe 3 : Explication de l'agent IA
    auto *grpExplication = new QGroupBox(QStringLiteral("3. Analyse & Recommandations de l'agent IA"), this);
    auto *layExp = new QVBoxLayout(grpExplication);
    m_txtExplication = new QTextEdit(this);
    m_txtExplication->setReadOnly(true);
    m_txtExplication->setFixedHeight(75);
    layExp->addWidget(m_txtExplication);
    layoutPrincipal->addWidget(grpExplication);

    // Barre d'actions
    auto *layBoutons = new QHBoxLayout();
    layBoutons->addStretch();

    m_btnRegenerer = new QPushButton(QStringLiteral("🔄 Réanalyser"), this);
    m_btnAnnuler = new QPushButton(QStringLiteral("Annuler"), this);
    m_btnConfirmer = new QPushButton(QStringLiteral("✓ Confirmer et créer la garde"), this);
    m_btnConfirmer->setObjectName(QStringLiteral("btnConfirmer"));
    m_btnConfirmer->setEnabled(false);

    layBoutons->addWidget(m_btnRegenerer);
    layBoutons->addWidget(m_btnAnnuler);
    layBoutons->addWidget(m_btnConfirmer);
    layoutPrincipal->addLayout(layBoutons);

    connect(m_btnRegenerer, &QPushButton::clicked, this, &DialogGardeIA::onRegenerer);
    connect(m_btnAnnuler, &QPushButton::clicked, this, &DialogGardeIA::onAnnuler);
    connect(m_btnConfirmer, &QPushButton::clicked, this, &DialogGardeIA::onConfirmer);
}

void DialogGardeIA::executerAnalyse()
{
    m_progBar->show();
    m_lblStatut->setText(QStringLiteral("Connexion à la base de données et analyse intelligente en cours..."));
    m_btnConfirmer->setEnabled(false);
    m_btnRegenerer->setEnabled(false);
    qApp->processEvents();

    m_proposition = AgentGardeIA::genererProposition();

    m_progBar->hide();
    m_btnRegenerer->setEnabled(true);

    afficherProposition(m_proposition);
}

void DialogGardeIA::afficherProposition(const PropositionGardeIA &prop)
{
    if (!prop.valide) {
        m_lblStatut->setText(QStringLiteral("⚠ Impossible de générer une garde complète."));
        m_lblPeriode->setText(QStringLiteral("Non déterminé"));
        m_lblHoraires->setText(QStringLiteral("—"));
        m_lblEffectif->setText(QStringLiteral("—"));
        m_tblEmployes->setRowCount(0);
        m_txtExplication->setHtml(QStringLiteral("<b style='color:#ff5555;'>Problème détecté :</b><br>") + prop.messageErreur);
        m_btnConfirmer->setEnabled(false);
        return;
    }

    m_lblStatut->setText(QStringLiteral("✓ Proposition prête à être validée."));
    m_lblPeriode->setText(QString("%1 — Tour de %2").arg(prop.date.toString("dddd dd MMMM yyyy"), prop.type));
    m_lblHoraires->setText(QString("%1 à %2").arg(prop.heureDebut, prop.heureFin));
    m_lblEffectif->setText(QString("%1 sapeurs-pompiers requis").arg(prop.effectifRequis));

    m_tblEmployes->setRowCount(prop.employesRecommandes.size());
    for (int r = 0; r < prop.employesRecommandes.size(); ++r) {
        const Employe &e = prop.employesRecommandes[r];
        m_tblEmployes->setItem(r, 0, new QTableWidgetItem(e.id));
        m_tblEmployes->setItem(r, 1, new QTableWidgetItem(e.nomComplet()));
        m_tblEmployes->setItem(r, 2, new QTableWidgetItem(e.grade));
        m_tblEmployes->setItem(r, 3, new QTableWidgetItem(e.poste));
        m_tblEmployes->setItem(r, 4, new QTableWidgetItem(QString::number(e.heures) + " h/sem"));
    }

    m_txtExplication->setHtml(QStringLiteral("<b style='color:#66ff88;'>Rapport de l'IA :</b><br>") + prop.explicationIA);
    m_btnConfirmer->setEnabled(true);
}

void DialogGardeIA::onRegenerer()
{
    executerAnalyse();
}

void DialogGardeIA::onAnnuler()
{
    reject();
}

void DialogGardeIA::onConfirmer()
{
    if (!m_proposition.valide) return;

    // Demande formelle de confirmation
    const auto reponse = QMessageBox::question(
        this,
        QStringLiteral("Confirmation de création"),
        QStringLiteral("Voulez-vous enregistrer cette garde pour le %1 (%2 %3-%4) avec les %5 employés sélectionnés ?")
            .arg(m_proposition.date.toString("dd/MM/yyyy"))
            .arg(m_proposition.type, m_proposition.heureDebut, m_proposition.heureFin)
            .arg(m_proposition.employesRecommandes.size()),
        QMessageBox::Yes | QMessageBox::No
    );

    if (reponse != QMessageBox::Yes) {
        return;
    }

    // Sauvegarde en base de données avec re-validation atomique
    m_btnConfirmer->setEnabled(false);
    m_btnRegenerer->setEnabled(false);

    QString idGeneree;
    QString erreur;
    if (!AgentGardeIA::enregistrerProposition(m_proposition, idGeneree, erreur)) {
        QMessageBox::critical(this, QStringLiteral("Échec de création"),
                              QStringLiteral("La garde n'a pas pu être enregistrée :\n%1").arg(erreur));
        m_btnConfirmer->setEnabled(true);
        m_btnRegenerer->setEnabled(true);
        return;
    }

    m_idCreee = idGeneree;
    QMessageBox::information(this, QStringLiteral("Succès"),
                             QStringLiteral("La garde #%1 a été créée avec succès et les %2 affectations d'employés ont été enregistrées dans la table AFFECTE.")
                                 .arg(m_idCreee)
                                 .arg(m_proposition.employesRecommandes.size()));
    accept();
}
