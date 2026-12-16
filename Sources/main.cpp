#include "../Includes/Configuration/Option.h"
#include "../Includes/Energy/EnergyCalculator.h"
#include "../Includes/PackingFraction/PackingFractionProfileCalculator.h"
#include "../Includes/Convection/ConvectionCalculator.h"
#include "../Includes/Contact/ContactReader.h"
#include "../Includes/Contact/ContactAnalyzer.h"
#include "../Includes/Repository/containerrepository.h"
#include "../Includes/Repository/sphererepository.h"

using namespace std;

int main(int argc,char **argv){
	SphereRepository sphr {};
	ContainerRepository ctr {};
	Option opt;
	if(opt.Management(argv,argc) == 0)
		return 0;

	// Conversion des fichiers de contacts uniquement
	if(opt.convertContacts[0] != '\0') {
		ContactReader::convertAll(opt.directory, opt.convertContacts);
		return 0;
	}

	sphr.load(opt.directory);
	ctr.load(opt.directory);

	// Analyse des contacts (sur demande : -contacts ou -only-contacts)
	if(opt.contacts) {
		ContactAnalyzer contact_analyzer(ctr, sphr, opt, opt.directory);
		contact_analyzer.run();
		if(opt.onlyContacts)
			return 0;
	}

	PackingFractionProfileCalculator pfpc(ctr);
	pfpc.computePackingFractionProfile(sphr);
	pfpc.computePackingFraction();
	pfpc.exportProfiles(opt.directory);
	pfpc.exportPackingFractions(opt.directory);

	EnergyCalculator energy_calculator(ctr);
	energy_calculator.computeEnergy(sphr);
	energy_calculator.exportEnergy(opt.directory);

	ConvectionCalculator convection_calculator(ctr);
	convection_calculator.computeConvectionData(sphr);
	convection_calculator.exportConvectionData(opt.directory);

	/*
	 * TODO
	 * (1) identifier le container : parallélipidède ou cylindrique
	 * (2) calcul de phi(z) par tranche dz du fond vers la surface
	 * (3.a) déterminer une zone stable sans effet de bord
	 * (3.b) calculer la moyenne de compacité sur cette zone
	 * (3.c) définir la hauteur de l'empilement sur base du volume de grain de la compacité
	 * (3.d) confronter la valeur obtenue avec la surface libre de l'empilement
	 * (4) définir une hauteur par quantile à 5% ou 1% comme valeur limite
	 */


	return 0;
}
