#include "../../Includes/Configuration/Option.h"

#include <cstring>
#include <algorithm>
#include <iostream>
#include <cstdlib>

namespace {
	void printHelpContacts() {
		printf("\nContact analysis (Out/contactD_<n>.bin or .txt, SandPanda options -ocv / -oc):\n");
		printf("\t-contacts            analyse the contacts (profiles vs depth, global metrics, gnuplot scripts)\n");
		printf("\t-only-contacts       same, without the packing fraction / energy / convection analyses\n");
		printf("\t-first n -last n -step n   records analysed (default: all)\n");
		printf("\t-dz x                slice thickness in mean grain diameters (default 2)\n");
		printf("\t-rho x               grain density in kg/m^3 (default 2500)\n");
		printf("\t-mu x                wall friction coefficient (default: read in Export/data.txt)\n");
		printf("\t-plot                run gnuplot on the generated scripts\n");
		printf("\t-convert-contacts txt2bin|bin2txt   convert all Out/contactD_<n> files and exit\n");
	}
}

Option::Option() noexcept {
	sprintf(directory,"./");
}

int Option::Management(char **argv, int argc) noexcept {
	list = argv;
	Nlist = argc;
	for(int i = 1 ; i < argc ; i++){
		if(argv[i][0] == 45){
			switch(argv[i][1]){
				case 'h':
					if(!strcmp(argv[i], "-help")){
						printf("SandPandaAnalytics\nOptions are :\n");
						printf("\t-p or -parallel for parallel contact detection with OpenMP\n");
						printf("\t-s or -sequential for sequential contact detection (default option)\n");
						printf("\t-d or -directory to indicate the current directory of the simulation (default option is the current directory)\n");
						printHelpContacts();
						return 0;
					}
					if(!strcmp(argv[i], "-h")){
						printf("SandPandaAnalytics\nOptions are :\n");
						printf("\t-p or -parallel for parallel contact detection with OpenMP\n");
						printf("\t-s or -sequential for sequential contact detection (default option)\n");
						printf("\t-d or -directory to indicate the current directory of the simulation (default option is the current directory)\n");
						printHelpContacts();
						return 0;
					}
					break;
				case 'p':
					if(!strcmp(argv[i], "-plot")){
						plot = true;
						break;
					}
					if(!strcmp(argv[i], "-parallel")){
						printf("Parallel\n");
						sscanf(argv[i+1],"%d",&Nprocess);
						i++;
						parallel = 1;
					}
					if(!strcmp(argv[i], "-p")){
						printf("Parallel\n");
						sscanf(argv[i+1],"%d",&Nprocess);
						i++;
						parallel = 1;
					}
					break;
				case 's':
					if(!strcmp(argv[i], "-step") && i+1 < argc){
						step = std::max(1, atoi(argv[++i]));
						break;
					}
					if(!strcmp(argv[i], "-sequential")){
						printf("Sequential\n");
						parallel = 0;
					}
					if(!strcmp(argv[i], "-s")){
						printf("Sequential\n");
						parallel = 0;
					}
					break;
				case 'c':
					if(!strcmp(argv[i], "-contacts")){
						contacts = true;
					}
					if(!strcmp(argv[i], "-convert-contacts") && i+1 < argc){
						snprintf(convertContacts, sizeof(convertContacts), "%s", argv[++i]);
					}
					break;
				case 'o':
					if(!strcmp(argv[i], "-only-contacts")){
						contacts = true;
						onlyContacts = true;
					}
					break;
				case 'f':
					if(!strcmp(argv[i], "-first") && i+1 < argc)
						first = std::max(0, atoi(argv[++i]));
					break;
				case 'l':
					if(!strcmp(argv[i], "-last") && i+1 < argc)
						last = atoi(argv[++i]);
					break;
				case 'r':
					if(!strcmp(argv[i], "-rho") && i+1 < argc)
						rho = atof(argv[++i]);
					break;
				case 'm':
					if(!strcmp(argv[i], "-mu") && i+1 < argc)
						mu = atof(argv[++i]);
					break;
				case 'd':
					if(!strcmp(argv[i], "-dz") && i+1 < argc){
						dz = atof(argv[++i]);
						break;
					}
					if(!strcmp(argv[i], "-directory")){
						sscanf(argv[i+1],"%s",directory);
						printf("Directory : %s\n",directory);
						i++;
					}
					if(!strcmp(argv[i], "-d")){
						sscanf(argv[i+1],"%s",directory);
						printf("Directory : %s\n",directory);
						i++;
					}
					break;
				default: ;
			}
		}
	}
	return 1;
}

void Option::Record() noexcept {
	// Enregistrement des options
	FILE *ft;
	char FileName[2048];
	sprintf(FileName,"%s/option.txt",directory);
	ft =fopen(FileName,"w");
	for(int i = 1 ; i < Nlist ; i++){
		if(list[i][0] == 45){
			fprintf(ft,"\n%s ",list[i]);
		}
		else{
			fprintf(ft,"%s ",list[i]);
		}
	}
	fclose(ft);
	fflush(ft);
}
