#pragma once

#include <array>
#include <limits>
#include <string>
#include <vector>

#include "ContactReader.h"

class ContainerRepository;
class SphereRepository;
class Option;

// Géométrie du container utilisée pour les tranches : cône / cylindre d'axe vertical
// (le premier cône du container) ou boîte formée par les plans.
class ContainerGeometry {
public:
    explicit ContainerGeometry(const ContainerRepository& ctr);

    [[nodiscard]] bool isCone() const { return cone; }
    [[nodiscard]] double bottom(int k) const;                 // z du fond à l'image k
    [[nodiscard]] double axisX(int k) const;                  // axe vertical (contraintes radiales)
    [[nodiscard]] double axisY(int k) const;
    [[nodiscard]] double section(int k, double z) const;      // aire de la section horizontale
    [[nodiscard]] double perimeter(int k, double z) const;    // périmètre de la section
    [[nodiscard]] double sliceVolume(int k, double z1, double z2) const;
    [[nodiscard]] double lateralArea(int k, double z1, double z2) const;

private:
    bool cone{false};
    double r0{0}, r1{0}, h{0};
    std::vector<double> cx, cy, cz;          // centre du cône par image
    std::array<double, 6> box{};             // xmin xmax ymin ymax zmin zmax
    [[nodiscard]] double radius(int k, double z) const;
};

// Analyse des fichiers de contacts : profils par tranche en fonction de la profondeur
// (entre les grains et sur la paroi), grandeurs globales par enregistrement,
// distribution des forces, ajustement de Janssen et scripts gnuplot.
// Sorties dans <directory>/Contacts/ (colonnes séparées par des tabulations, en-têtes "#").
class ContactAnalyzer {
public:
    ContactAnalyzer(const ContainerRepository& ctr, const SphereRepository& sphr,
                    const Option& opt, std::string directory);

    // Analyse les enregistrements sélectionnés ; renvoie le nombre d'enregistrements analysés
    int run();

private:
    // Grandeurs accumulées dans une tranche
    struct Slice {
        double zLow{}, zHigh{};
        double depth{};          // profondeur du milieu de la tranche sous la surface libre
        double volume{};
        double lateralArea{};
        double section{};
        double perimeter{};
        int grains{};
        double solidVolume{};    // volume de grains dans la tranche (calottes exactes)
        double contactSum{};     // somme des coordinences des grains de la tranche
        double sigma[3][3]{};    // somme des tenseurs des grains (contacts grain-grain)
        double srr{}, stt{}, srz{};
        double weightAbove{};    // poids des grains au-dessus du milieu de la tranche
        int wallContacts{};
        int wallSliding{};
        double wallNormal{};     // somme des |F.n| (paroi latérale)
        double wallShear{};      // somme des composantes verticales de F_t sur les grains
    };

    // Moyenne sur les enregistrements, par indice de tranche (profondeur alignée sur la surface)
    struct MeanSlice {
        int frames{};
        double depth{}, thickness{}, grains{}, phi{}, z{};
        double szz{}, srr{}, stt{}, srz{}, p{}, q{}, shydro{};
        double wallContacts{}, wallSliding{}, sigmaW{}, tauW{};
    };

    struct FitResult {
        double sigmaInf{std::numeric_limits<double>::quiet_NaN()};
        double lambda{std::numeric_limits<double>::quiet_NaN()};
        double relRms{std::numeric_limits<double>::quiet_NaN()};
    };

    const ContainerRepository& ctr;
    const SphereRepository& sphr;
    const Option& opt;
    std::string directory;
    std::string outDir;
    ContainerGeometry geometry;
    SimulationParameters params;
    double mu{};                         // frottement aux parois (option ou data.txt)
    double meanDiameter{};
    std::vector<int> numToIndex;
    std::vector<double> mass;

    std::vector<MeanSlice> meanProfile;
    std::vector<double> forceHistogram;  // P(f_n/<f_n>), contacts grain-grain
    double forceHistogramTotal{0};
    std::vector<int> analysedFrames;
    std::vector<FitResult> fits;
    FitResult meanFit;                   // ajustement de Janssen du profil moyen

    bool analyseFrame(int k, FILE* global);
    static FitResult fitJanssen(const std::vector<double>& depth, const std::vector<double>& sigma);
    void writeMeanProfile() const;
    void writeForceDistribution() const;
    void writeGnuplotScripts() const;
};
