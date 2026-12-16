#pragma once

class Option{
private:
	char **list{};
	int Nlist{};
public:
	int Nprocess,parallel;
	char directory[1024]{};

	// Analyse des contacts (désactivée par défaut : fichiers volumineux)
	bool contacts{false};
	int first{0};              // premier enregistrement analysé
	int last{-1};              // dernier (-1 = jusqu'au dernier fichier grain)
	int step{1};               // pas entre les enregistrements
	double dz{2.0};            // épaisseur des tranches, en diamètres moyens
	double rho{2500.0};        // masse volumique des grains (kg/m^3)
	double mu{-1.0};           // frottement aux parois (-1 = lu dans Export/data.txt)
	bool plot{false};          // lance gnuplot sur les scripts générés
	char convertContacts[16]{};// "txt2bin" ou "bin2txt"
	bool onlyContacts{false};  // n'exécute que l'analyse des contacts
	Option() noexcept;
	int Management(char **argv, int argc) noexcept;
	void Record() noexcept;
};
