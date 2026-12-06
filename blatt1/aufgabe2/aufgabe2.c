#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>


// Gemeinsame Variablen (nur mit gesperrtem Mutex benutzen)
int *puffer;                // Ringpuffer
int kapazitaet;
int elemente_pro_produzent;
int anzahl_im_puffer = 0;
int anfang = 0;             // hier wird entnommen
int ende = 0;               // hier wird eingefügt
int naechste_id = 0;        // ID für das nächste Element
int puffer_geschlossen = 0;

// Kontrolle
int *verbraucht;            // wie oft wurde jedes Element entnommen?
int naechste_entnahme = 0;  // für die FIFO-Prüfung
int fifo_korrekt = 1;

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t puffer_nicht_voll = PTHREAD_COND_INITIALIZER;
pthread_cond_t puffer_nicht_leer = PTHREAD_COND_INITIALIZER;


// Prüft den Rückgabewert einer pthread-Funktion (0 = alles gut)
void pruefe(int fehler, char *was)
{
    if (fehler != 0) {
        printf("Fehler bei %s: %d\n", was, fehler);
        exit(EXIT_FAILURE);
    }
}


// Fügt ein neues Element ein.
// Rückgabe: 0 = eingefügt, -1 = Puffer geschlossen, Element abgelehnt
int einfuegen(void)
{
    pruefe(pthread_mutex_lock(&mutex), "pthread_mutex_lock");

    // Warten, solange der Puffer voll ist (while: nach dem Aufwachen neu prüfen)
    while (anzahl_im_puffer == kapazitaet && !puffer_geschlossen) {
        pruefe(pthread_cond_wait(&puffer_nicht_voll, &mutex), "pthread_cond_wait");
    }

    if (puffer_geschlossen) {
        pruefe(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");
        return -1;
    }

    puffer[ende] = naechste_id++;
    ende = (ende + 1) % kapazitaet;
    anzahl_im_puffer++;

    pruefe(pthread_cond_signal(&puffer_nicht_leer), "pthread_cond_signal");
    pruefe(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");
    return 0;
}


void *produzent(void *argument)
{
    (void)argument;     // nicht benutzt
    for (int i = 0; i < elemente_pro_produzent; i++) {
        if (einfuegen() == -1) {
            break;
        }
    }
    return NULL;
}


void *konsument(void *argument)
{
    (void)argument;     // nicht benutzt
    while (1) {
        pruefe(pthread_mutex_lock(&mutex), "pthread_mutex_lock");

        // Warten, solange der Puffer leer und noch offen ist
        while (anzahl_im_puffer == 0 && !puffer_geschlossen) {
            pruefe(pthread_cond_wait(&puffer_nicht_leer, &mutex), "pthread_cond_wait");
        }

        // Leer und geschlossen: nichts mehr zu tun
        if (anzahl_im_puffer == 0) {
            pruefe(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");
            return NULL;
        }

        // Ältestes Element entnehmen
        int id = puffer[anfang];
        anfang = (anfang + 1) % kapazitaet;
        anzahl_im_puffer--;

        if (id != naechste_entnahme) {
            fifo_korrekt = 0;
        }
        naechste_entnahme++;
        verbraucht[id]++;

        pruefe(pthread_cond_signal(&puffer_nicht_voll), "pthread_cond_signal");
        pruefe(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");
    }
}


int main(int argc, char *argv[])
{
    if (argc != 5) {
        printf("Aufruf: %s produzenten konsumenten kapazitaet elemente\n", argv[0]);
        return EXIT_FAILURE;
    }

    int anzahl_produzenten = atoi(argv[1]);
    int anzahl_konsumenten = atoi(argv[2]);
    kapazitaet = atoi(argv[3]);
    elemente_pro_produzent = atoi(argv[4]);

    if (anzahl_produzenten < 1 || anzahl_konsumenten < 1 ||
        kapazitaet < 1 || elemente_pro_produzent < 1) {
        printf("Alle Eingaben muessen mindestens 1 sein\n");
        return EXIT_FAILURE;
    }
    if ((long)anzahl_produzenten * elemente_pro_produzent > INT_MAX) {
        printf("Zu viele Elemente\n");
        return EXIT_FAILURE;
    }
    int gesamt_elemente = anzahl_produzenten * elemente_pro_produzent;

    puffer = malloc(kapazitaet * sizeof(int));
    verbraucht = calloc(gesamt_elemente, sizeof(int));
    if (puffer == NULL || verbraucht == NULL) {
        printf("Speicher konnte nicht reserviert werden\n");
        return EXIT_FAILURE;
    }

    pthread_t produzenten[anzahl_produzenten];
    pthread_t konsumenten[anzahl_konsumenten];

    for (int i = 0; i < anzahl_konsumenten; i++) {
        pruefe(pthread_create(&konsumenten[i], NULL, konsument, NULL), "pthread_create");
    }
    for (int i = 0; i < anzahl_produzenten; i++) {
        pruefe(pthread_create(&produzenten[i], NULL, produzent, NULL), "pthread_create");
    }

    // Auf alle Produzenten warten
    for (int i = 0; i < anzahl_produzenten; i++) {
        pruefe(pthread_join(produzenten[i], NULL), "pthread_join");
    }

    // Puffer schließen und alle wartenden Threads wecken
    pruefe(pthread_mutex_lock(&mutex), "pthread_mutex_lock");
    puffer_geschlossen = 1;
    pruefe(pthread_cond_broadcast(&puffer_nicht_leer), "pthread_cond_broadcast");
    pruefe(pthread_cond_broadcast(&puffer_nicht_voll), "pthread_cond_broadcast");
    pruefe(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");

    // Test: Einfügen nach dem Schließen muss abgelehnt werden
    if (einfuegen() == -1) {
        printf("Einfuegen nach dem Schliessen: abgelehnt\n");
    }
    else {
        printf("Einfuegen nach dem Schliessen: FEHLER, wurde angenommen\n");
    }

    // Auf alle Konsumenten warten
    for (int i = 0; i < anzahl_konsumenten; i++) {
        pruefe(pthread_join(konsumenten[i], NULL), "pthread_join");
    }

    // Ergebnis prüfen: jedes Element genau einmal entnommen?
    int alles_korrekt = (naechste_id == gesamt_elemente);
    for (int i = 0; i < gesamt_elemente; i++) {
        if (verbraucht[i] != 1) {
            alles_korrekt = 0;
        }
    }

    printf("Erzeugte Elemente: %d\n", naechste_id);
    printf("Entnommene Elemente: %d\n", naechste_entnahme);
    printf("FIFO-Reihenfolge: %s\n", fifo_korrekt ? "korrekt" : "FEHLER");

    if (alles_korrekt && fifo_korrekt) {
        printf("Ergebnis: Alle Elemente genau einmal entnommen\n");
    }
    else {
        printf("Ergebnis: FEHLER bei der Verarbeitung\n");
    }

    pruefe(pthread_mutex_destroy(&mutex), "pthread_mutex_destroy");
    pruefe(pthread_cond_destroy(&puffer_nicht_voll), "pthread_cond_destroy");
    pruefe(pthread_cond_destroy(&puffer_nicht_leer), "pthread_cond_destroy");
    free(puffer);
    free(verbraucht);

    return EXIT_SUCCESS;
}
