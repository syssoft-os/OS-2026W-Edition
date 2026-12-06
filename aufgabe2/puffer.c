// Aufgabe 2: Beschraenkter FIFO-Puffer fuer mehrere Produzenten und Konsumenten
// Synchronisation: ein Mutex + zwei Bedingungsvariablen (nicht_voll, nicht_leer).
#include <pthread.h>
#include "../common.h"

// Ringpuffer
typedef struct {
    int *elemente;          // Speicherplaetze
    int kapazitaet;         // maximale Anzahl Elemente
    int kopf;               // hier wird als naechstes entnommen
    int ende;               // hier wird als naechstes eingefuegt
    int anzahl;             // aktuell gespeicherte Elemente
    int geschlossen;        // 1 = keine neuen Elemente mehr
    pthread_mutex_t m;
    pthread_cond_t nicht_voll;   // Produzenten warten hier
    pthread_cond_t nicht_leer;   // Konsumenten warten hier
} puffer_t;

puffer_t puf;

void puffer_init(int kap) {
    puf.elemente = malloc(kap * sizeof(int));
    if (puf.elemente == NULL) { printf("malloc-Fehler\n"); exit(1); }
    puf.kapazitaet = kap;
    puf.kopf = puf.ende = puf.anzahl = 0;
    puf.geschlossen = 0;
    check(pthread_mutex_init(&puf.m, NULL), "mutex_init");
    check(pthread_cond_init(&puf.nicht_voll, NULL), "cond_init");
    check(pthread_cond_init(&puf.nicht_leer, NULL), "cond_init");
}

// Einfuegen. Rueckgabe 0 = eingefuegt, -1 = abgelehnt (Puffer geschlossen).
int puffer_einfuegen(int element) {
    check(pthread_mutex_lock(&puf.m), "lock");
    // Wartepraedikat: warten, solange voll und nicht geschlossen.
    // "while" statt "if": nach dem Aufwachen wird die Bedingung erneut geprueft.
    while (puf.anzahl == puf.kapazitaet && !puf.geschlossen)
        check(pthread_cond_wait(&puf.nicht_voll, &puf.m), "cond_wait");
    if (puf.geschlossen) {                       // Festlegung: nach dem Schliessen abgelehnt
        check(pthread_mutex_unlock(&puf.m), "unlock");
        return -1;
    }
    puf.elemente[puf.ende] = element;
    puf.ende = (puf.ende + 1) % puf.kapazitaet;  // im Kreis weiter
    puf.anzahl++;
    check(pthread_cond_signal(&puf.nicht_leer), "signal");   // einen Konsumenten wecken
    check(pthread_mutex_unlock(&puf.m), "unlock");
    return 0;
}

// Entnehmen. Rueckgabe 0 = Element erhalten, -1 = Puffer leer und geschlossen.
int puffer_entnehmen(int *element) {
    check(pthread_mutex_lock(&puf.m), "lock");
    while (puf.anzahl == 0 && !puf.geschlossen)  // Wartepraedikat: leer und offen
        check(pthread_cond_wait(&puf.nicht_leer, &puf.m), "cond_wait");
    if (puf.anzahl == 0) {                       // leer und geschlossen
        check(pthread_mutex_unlock(&puf.m), "unlock");
        return -1;
    }
    *element = puf.elemente[puf.kopf];           // Restelemente werden auch nach dem Schliessen entnommen
    puf.kopf = (puf.kopf + 1) % puf.kapazitaet;
    puf.anzahl--;
    check(pthread_cond_signal(&puf.nicht_voll), "signal");   // einen Produzenten wecken
    check(pthread_mutex_unlock(&puf.m), "unlock");
    return 0;
}

// Schliessen: alle wartenden Threads wecken (broadcast), damit Konsumenten enden koennen.
void puffer_schliessen(void) {
    check(pthread_mutex_lock(&puf.m), "lock");
    puf.geschlossen = 1;
    check(pthread_cond_broadcast(&puf.nicht_leer), "broadcast");
    check(pthread_cond_broadcast(&puf.nicht_voll), "broadcast");
    check(pthread_mutex_unlock(&puf.m), "unlock");
}

// Test
int P, K;               // Anzahl Produzenten, Elemente pro Produzent
int *entnommen;         // entnommen[id] = wie oft Element id entnommen wurde
pthread_mutex_t statistik_m = PTHREAD_MUTEX_INITIALIZER;

void *produzent(void *arg) {
    int nr = *(int *)arg;                        // Nummer dieses Produzenten
    for (int i = 0; i < K; i++) {
        int id = nr * K + i;                     // eindeutige Kennung
        if (puffer_einfuegen(id) != 0) {
            printf("FEHLER: Einfuegen unerwartet abgelehnt\n");
            exit(1);
        }
    }
    return NULL;
}

void *konsument(void *arg) {
    (void)arg;
    int id;
    while (puffer_entnehmen(&id) == 0) {
        check(pthread_mutex_lock(&statistik_m), "lock");
        entnommen[id]++;
        check(pthread_mutex_unlock(&statistik_m), "unlock");
    }
    return NULL;                                 // Puffer leer und geschlossen
}

int main(int argc, char *argv[]) {
    if (argc != 5) {
        printf("Aufruf: %s <Kapazitaet> <Produzenten> <Konsumenten> <Elemente pro Produzent>\n", argv[0]);
        return 1;
    }
    int kap = atoi(argv[1]);
    P = atoi(argv[2]);
    int C = atoi(argv[3]);
    K = atoi(argv[4]);
    if (kap <= 0 || P <= 0 || C <= 0 || K <= 0) { printf("Alle Werte muessen > 0 sein\n"); return 1; }

    puffer_init(kap);
    entnommen = calloc((size_t)P * K, sizeof(int));
    if (entnommen == NULL) { printf("calloc-Fehler\n"); return 1; }

    pthread_t prod[P], kons[C];
    int nummer[P];
    for (int i = 0; i < C; i++)
        check(pthread_create(&kons[i], NULL, konsument, NULL), "pthread_create");
    for (int i = 0; i < P; i++) {
        nummer[i] = i;
        check(pthread_create(&prod[i], NULL, produzent, &nummer[i]), "pthread_create");
    }

    for (int i = 0; i < P; i++) check(pthread_join(prod[i], NULL), "pthread_join");
    puffer_schliessen();                         // alle Produzenten sind fertig
    for (int i = 0; i < C; i++) check(pthread_join(kons[i], NULL), "pthread_join");

    // Pruefen: jedes Element genau einmal entnommen?
    int fehler = 0;
    for (int id = 0; id < P * K; id++)
        if (entnommen[id] != 1) fehler++;

    // Festgelegtes Verhalten nach dem Schliessen testen
    int nach_schliessen = puffer_einfuegen(999999);

    printf("Kap=%d P=%d C=%d K=%d: %d Elemente, %s; Einfuegen nach Schliessen: %s\n",
           kap, P, C, K, P * K, fehler == 0 ? "jedes genau einmal entnommen OK" : "FEHLER",
           nach_schliessen == -1 ? "abgelehnt (OK)" : "FEHLER");

    free(entnommen);
    free(puf.elemente);
    check(pthread_mutex_destroy(&puf.m), "mutex_destroy");
    check(pthread_cond_destroy(&puf.nicht_voll), "cond_destroy");
    check(pthread_cond_destroy(&puf.nicht_leer), "cond_destroy");
    return fehler == 0 ? 0 : 1;
}
