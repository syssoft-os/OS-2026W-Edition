#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

int *puffer;
int kapazitaet;
int gerade_im_puffer = 0;
int anfang = 0; //entnahme
int ende = 0; //einfügen
int geschlossen = 0;

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
//Bedingunsvariablen
pthread_cond_t voll = PTHREAD_COND_INITIALIZER;
pthread_cond_t leer = PTHREAD_COND_INITIALIZER;

int elemente_pro_produzent;
int* entnommen; 


void check(int ergebnis) {
    if (ergebnis != 0) {
        printf("Fehler: %s\n", strerror(ergebnis));
        exit(1);
    }
}

int element_einfuegen(int element){
    check(pthread_mutex_lock(&mutex));
    // Wenn Puffer voll ist, wartet Produzent 
    while (gerade_im_puffer == kapazitaet && !geschlossen){ //Puffer voll
        check(pthread_cond_wait(&voll, &mutex)); //mutex abgeben, sleep, mutex zurück
    } 
    // nichts mehr in den Puffer legen wnen geschlossen
    if (geschlossen){
        check(pthread_mutex_unlock(&mutex));
        return -1;
    }

    puffer[ende] = element;
    ende = (ende + 1) % kapazitaet;
    gerade_im_puffer++;
    check(pthread_cond_signal(&leer)); // Konsument wecken, weil puffer nicht mehr leer
    check(pthread_mutex_unlock(&mutex));
    return 0; 
}


int element_entnehmen(void){
    check(pthread_mutex_lock(&mutex));
    // Wenn Puffer leer ist, wartet Konsument 
    while (gerade_im_puffer == 0 && !geschlossen) { // Puffer leer
        check(pthread_cond_wait(&leer, &mutex));
    }
    if (gerade_im_puffer == 0 && geschlossen) { // verbleibende Elemente werden ncoh entnommen 
        check(pthread_mutex_unlock(&mutex));
        return -1;
    }
    int element = puffer[anfang];
    anfang = (anfang + 1) % kapazitaet;
    gerade_im_puffer--;
    entnommen[element]++;
    check(pthread_cond_signal(&voll)); // Produzent wecken, weil Puffer nicht mehr voll 
    check(pthread_mutex_unlock(&mutex));
    return element;
}

void puffer_schliessen(void){
    // endloses laufen verhindern, alle konsumenten/produzenten wecken 
    check(pthread_mutex_lock(&mutex));
    geschlossen = 1;
    check(pthread_cond_broadcast(&leer));
    check(pthread_cond_broadcast(&voll));
    check(pthread_mutex_unlock(&mutex));
}

void* produzent(void*arg){
    int nr = *(int*)arg; 
    for (int i = 0; i < elemente_pro_produzent; i++) {
        element_einfuegen(nr * elemente_pro_produzent + i); //eindeutige nr pro Element
    }
    return NULL;
}

void* konsument(void*arg){
    while (element_entnehmen() != -1) {
        // entnehmen, bis Puffer leer und geschlossen ist
    }
    return NULL;
}


int main(int argc, char* argv[]) {
    if (argc != 5){
        printf("falsche Anzahl an command line Argumenten!");
        return 1;
    }

    kapazitaet = atoi(argv[1]);
    int anzahl_produzenten = atoi(argv[2]);
    int anzahl_konsumenten = atoi(argv[3]);
    elemente_pro_produzent = atoi(argv[4]);

    // Fehler abfangen 
    if (kapazitaet <= 0 || anzahl_produzenten <= 0 || anzahl_konsumenten <= 0 || elemente_pro_produzent <= 0) {
        printf("Alle Werte muessen größer als 0 sein\n");
        return 1;
    }
    int elemente_gesamt = anzahl_produzenten * elemente_pro_produzent; 
    puffer = malloc(kapazitaet * sizeof(int));  // speicher anlegen/reservieren
    entnommen = calloc(elemente_gesamt, sizeof(int));                   
    if (puffer == NULL || entnommen == NULL) {
        printf("Fehler: kein Speicher\n");
        return 1;
    }

    pthread_t produzenten[anzahl_produzenten];
    pthread_t konsumenten[anzahl_konsumenten];
    int nummern[anzahl_produzenten];

    for (int i = 0; i < anzahl_konsumenten; i++) {
        check(pthread_create(&konsumenten[i], NULL, konsument, NULL));
    }
    for (int i = 0; i < anzahl_produzenten; i++) {
        nummern[i] = i;
        check(pthread_create(&produzenten[i], NULL, produzent, &nummern[i]));
    }

    for (int i = 0; i < anzahl_produzenten; i++) { // warten, bis alle Produzenten fertig sind
        check(pthread_join(produzenten[i], NULL));
    }
    puffer_schliessen();
    for (int i = 0; i < anzahl_konsumenten; i++) { // warten, bis alle Konsumenten fertig sind
        check(pthread_join(konsumenten[i], NULL));
    }

    int fehler = 0;
    for (int id = 0; id < elemente_gesamt; id++) {
        if (entnommen[id] != 1) fehler++;
    }

    printf("erzeugt = %d, Elemente nicht genau einmal entnommen = %d\n", elemente_gesamt, fehler);
    printf("Einfügen nach dem Schliessen liefert: %d\n", element_einfuegen(0));

    free(puffer);
    free(entnommen);
    check(pthread_mutex_destroy(&mutex));
    check(pthread_cond_destroy(&voll));
    check(pthread_cond_destroy(&leer));

    // Programm starten/ neu kompilieren: 
        // clang -Wall -O0 aufgabe2.c -o aufgabe2

    // Code ausführen: 
        // ./aufgabe1 kapazität produzenten konsumenten elemente_pro_produzent 
}

