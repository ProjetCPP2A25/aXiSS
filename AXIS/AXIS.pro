QT += core gui widgets sql network serialport
CONFIG += c++17

TARGET = AXIS
TEMPLATE = app

# Une seule interface : axis.ui (Employés, Interventions, Véhicules, Matériels).
# Widgets personnalisés utilisés par axis.ui : BarChartWidget et DonutWidget (charts.h).
SOURCES += \
    main.cpp \
    axis.cpp \
    connexion.cpp \
    employe.cpp \
    intervention.cpp \
    materiel.cpp \
    vehicule.cpp \
    entretien.cpp \
    entretiendialog.cpp \
    charts.cpp \
    garde.cpp \
    affecte.cpp \
    agentgardeia.cpp \
    dialoggardeia.cpp \
    arduino.cpp \
    arduinostock.cpp \
    acceslog.cpp

HEADERS += \
    axis.h \
    connexion.h \
    employe.h \
    intervention.h \
    materiel.h \
    vehicule.h \
    entretien.h \
    entretiendialog.h \
    charts.h \
    garde.h \
    affecte.h \
    agentgardeia.h \
    dialoggardeia.h \
    arduino.h \
    arduinostock.h \
    acceslog.h

FORMS += \
    axis.ui

RESOURCES += \
    ressources.qrc

DISTFILES += \
    style.qss \
    sql/oracle_employe.sql \
    sql/oracle_login.sql \
    sql/oracle_vehicule.sql \
    sql/oracle_vehicule_exemples.sql \
    sql/utilisation_materiel.sql \
    sql/3_entretien_technicien.sql \
    sql/5_badge_acces.sql
