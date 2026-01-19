////////////////////////////////////////////////////////////////
//devoir3.cpp
//Créé par: Sara Séguin
//Modifié et complété par : THIERNO RASSID DIALLO
//Date: 14 novembre 2025
//Description : simulation de la gestion de la mémoire virtuelle
////////////////////////////////////////////////////////////////

#include <iostream>
#include <stdlib.h>
#include <stdio.h>
#include <sstream>
#include <vector>
#include <bitset>
#include <fstream>
#include <string>
#include <iomanip>

using namespace std;

#define PAGE_SIZE   256      //Taille d'une page (256 bytes)
#define FRAME_SIZE  256      //Taille d'une frame 
#define NUM_PAGES   256      //Nombre total de pages
#define NUM_FRAMES  256      //Nombre total de frames
#define TLB_SIZE    16       //Taille du TLB
#define MEMORY_SIZE 65536    //Taille du mémoire physique totale


// ------------------------ STRUCTURES -----------------------------

// Structure pour l'entrée dans la table de pages 
struct PageTableEntry {
    int  frameNumber;       //Numéro du frame physique associé
	bool present;           //Indique si la page est chargée en mémoire
};

// Structure pour une entrée du TLB
struct TLBEntry {
	int pageNumber;         // Numéro de page virtuelle
	int frameNumber;        // Frame physique correspondant
    int lastUsed;           // Utilisé pour l'algorithme LRU
};



////////////////////////////////////////////////////////////////
//Cette fonction créé un masque afin de lire les bits nécessaires. NE PAS MODIFIER ET UTILISER TEL QUEL DANS LE MAIN
//Créé par: Sara Séguin
//Modifié par:
//Description:
////////////////////////////////////////////////////////////////

// ------------------------ MASQUE -------------------------------

unsigned createMask(unsigned a, unsigned b)
{

	unsigned r = 0;
	for(unsigned i=a;i<=b;i++)
	{
		r |= 1 << i;
	}
	return r;
}


//////////////////////
//////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////
// PROGRAMME PRINCIPAL
//////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////
// 
// ------------------------ FONCTION PRINCIPALE -----------------

int main() {
    // ---------- Chargement des adresses logiques provenant du fichier --------------
    ifstream fichierAdresses("adresses.txt");
    if (!fichierAdresses.is_open()) {
        cerr << "Erreur: Impossible d'ouvrir adresses.txt" << endl;
        return 1;
    }

    vector<int> adressesLogiques;
    int addr;

    // Ici chaque adresse est stockée dans le vecteur 
    while (fichierAdresses >> addr) {
        adressesLogiques.push_back(addr & 0xFFFF);   // Ici je ne garde que les 16 bits
    }
    fichierAdresses.close();

    // ---------- Chargement du fichier binaire simuleDisque ---------------------------
    ifstream disque("simuleDisque.bin", ios::binary);
    if (!disque.is_open()) {
        cerr << "Erreur ouverture simuleDisque.bin" << endl;
        return 1;
    }

    // ---------- Mémoire physique + table pages + TLB -----------

    // Memoire physique simulé 
    vector<signed char> memPhys(MEMORY_SIZE);

    // Table de pages initialisée à "absente"
    vector<PageTableEntry> pageTable(NUM_PAGES, { -1, false });

    // TLB initialisé vide 
    vector<TLBEntry> TLB(TLB_SIZE, { -1, -1, 0 });

    // variables de gestion mémoire
    int nextFreeFrame = 0;      // Frame libre suivant  
    int timer = 0;              // Compteur pour LRU 

    // Sa me servira plutard au niveau de statistiques
    int tlbHits = 0;
    int pageFaults = 0;

    // Masques pour extraire page et offset
    unsigned maskOffset = createMask(0, 7);    // sa me permet d'extraire les bits de 0-7
    unsigned maskPage = createMask(8, 15);     // Ici aussi sa me permet d'extraire les bits de 8-15

    ofstream sortie("resultats.txt");          // Mon fichier de sortie "resultats.txt"

    // -------------------- DÉBUT TRAITEMENT DES ADRESSES LOGIQUES ---------------------
    for (int adresseVirtuelle : adressesLogiques) {
        timer++; // Avancée du temps pour LRU

        // Ici je procéde à l'extraction de page & offset
        int pageNumber = (adresseVirtuelle & maskPage) >> 8;
        int offset = adresseVirtuelle & maskOffset;

        int frameNumber = -1;
        bool tlbHit = false;

        // ------------ 1. Recherche dans le TLB -----------------
        for (int i = 0; i < TLB_SIZE; i++) {
            if (TLB[i].pageNumber == pageNumber) {
                tlbHit = true;
                frameNumber = TLB[i].frameNumber;
                TLB[i].lastUsed = timer;  // Mise à jour LRU
                tlbHits++;
                break;
            }
        }

        // ------------ 2. TLB MISS : vérification table pages ----
        if (!tlbHit) {

            // page non présente en memoire -> Page fault
            if (!pageTable[pageNumber].present) {
                pageFaults++;

                int frame = nextFreeFrame++;  // Allocation d'un frame
                pageTable[pageNumber].frameNumber = frame;
                pageTable[pageNumber].present = true;

                // Lecture de 256 bytes(la page) dans simuleDisque.bin
                disque.seekg(pageNumber * PAGE_SIZE, ios::beg);
                disque.read(reinterpret_cast<char*>(&memPhys[frame * PAGE_SIZE]), PAGE_SIZE);
            }

            frameNumber = pageTable[pageNumber].frameNumber;

            // ------------ 3. Mise à jour du TLB -----------------
            int LRU_index = 0;
            int minLRU = TLB[0].lastUsed;

            bool inserted = false;

            // Case vide -> insertion directe 
            for (int i = 0; i < TLB_SIZE; i++) {
                if (TLB[i].pageNumber == -1) {
                    TLB[i].pageNumber = pageNumber;
                    TLB[i].frameNumber = frameNumber;
                    TLB[i].lastUsed = timer;
                    inserted = true;
                    break;
                }
                // Ici j'essaye de trouvé le plus ancien LRU
                if (TLB[i].lastUsed < minLRU) {
                    minLRU = TLB[i].lastUsed;
                    LRU_index = i;
                }
            }
            // ICi Si aucune vide -> on remplace le LRU
            if (!inserted) {
                TLB[LRU_index].pageNumber = pageNumber;
                TLB[LRU_index].frameNumber = frameNumber;
                TLB[LRU_index].lastUsed = timer;
            }
        }

        // ------------ 4. Calcul adresse physique + Lecture valeur ---------------------
        int physicalAddress = frameNumber * FRAME_SIZE + offset;

        signed char valeur = memPhys[physicalAddress];

        // ------------ 5. Sortie fichier ------------------------------
        sortie << "Virtuelle : " << adresseVirtuelle
            << " Physique : " << physicalAddress
            << " Valeur dec : " << (int)valeur
            << " Valeur bin : " << bitset<8>(valeur)
            << endl;
    }

    sortie.close();
    disque.close();

    // ---------------------- STATISTIQUES ------------------------

    double tlbHitRate = (double)tlbHits / adressesLogiques.size() * 100.0;
    double pageFaultRate = (double)pageFaults / adressesLogiques.size() * 100.0;

    cout << "------ STATISTIQUES ------" << endl;
    cout << "Total adresses : " << adressesLogiques.size() << endl;
    cout << "TLB hits       : " << tlbHits << endl;
    cout << "TLB hit rate   : " << fixed << setprecision(2) << tlbHitRate << "%" << endl;
    cout << "Page faults    : " << pageFaults << endl;
    cout << "Page fault rate: " << pageFaultRate << "%" << endl;

    return 0;
}
