#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Contact tel qu'exporté par SandPanda (options -oc / -ocv)
//   Out/contactD_<n>.txt : type numA numB px py pz delta Stick nx ny nz tx ty tz Fx Fy Fz
//   Out/contactD_<n>.bin : en-tête "SPCT", version, nombre, taille d'enregistrement,
//                          puis int32 type numA numB Stick + float32 px..Fz (68 octets)
// F est la force appliquée à l'objet A (la sphère pour un contact avec une paroi).
struct ContactData {
    int type{};      // 0 grain-grain, 1 plan, 2 plan R (disque), 3 cône, 4 coude ; 10+ bodies
    int numA{};      // n° SandPanda de A
    int numB{};      // n° de B (sphère ou paroi)
    int stick{};     // 1 si collé
    double p[3]{};   // point de contact
    double delta{};  // interpénétration (négative)
    double n[3]{};   // normale
    double t[3]{};   // tangente
    double f[3]{};   // force sur A

    [[nodiscard]] bool isGrainGrain() const { return type == 0; }
    [[nodiscard]] bool isGrainWall() const { return type >= 1 && type <= 4; }
};

namespace ContactReader {
    // Chemin du fichier de contacts du n° n : binaire prioritaire, sinon texte ; vide si absent
    std::string contactFile(const std::string& directory, int n, bool* isBinary = nullptr);

    // Lit le fichier de contacts du n° n. Renvoie false si absent ou illisible.
    bool read(const std::string& directory, int n, std::vector<ContactData>& out);

    bool readText(const std::string& path, std::vector<ContactData>& out);
    bool readBinary(const std::string& path, std::vector<ContactData>& out);
    bool writeText(const std::string& path, const std::vector<ContactData>& contacts);
    bool writeBinary(const std::string& path, const std::vector<ContactData>& contacts);

    // Convertit tous les fichiers Out/contactD_<n> : "txt2bin" ou "bin2txt".
    // Renvoie le nombre de fichiers convertis.
    int convertAll(const std::string& directory, const std::string& mode);
}

// Paramètres utiles lus dans Export/data.txt (format SandPanda)
struct SimulationParameters {
    bool valid{false};
    double g{9.81};          // norme de la gravité
    double gdir[3]{0, 0, -1};// direction de la gravité
    double dts{0};           // intervalle entre deux enregistrements
    double t0{0};            // temps initial
    double mu{0};            // coefficient de frottement (statique pour le modèle 1)

    static SimulationParameters load(const std::string& directory);
    // Temps de l'enregistrement n (n si dts est inconnu)
    [[nodiscard]] double timeOf(int n) const { return valid && dts > 0 ? t0 + n * dts : n; }
};
