#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#define STARTGUTHABEN 1000


int modus;                      // 1 = feste Sperrreihenfolge, 2 = Deadlock möglich
int anzahl_konten;
int ueberweisungen_pro_thread;
long *guthaben;                 // Guthaben pro Konto
pthread_mutex_t *sperre;        // ein Mutex pro Konto
long *erfolge;                  // erfolgreiche Überweisungen pro Thread


// Prüft den Rückgabewert einer pthread-Funktion (0 = alles gut)
void pruefe(int fehler, char *was)
{
    if (fehler != 0) {
        printf("Fehler bei %s: %d\n", was, fehler);
        exit(EXIT_FAILURE);
    }
}


// Sperrt beide Konten.
// Modus 1: immer zuerst das Konto mit der kleineren Nummer -> kein Deadlock
// Modus 2: zuerst "von", dann "nach" -> Deadlock möglich
void sperren(int von, int nach)
{
    int erstes = von;
    int zweites = nach;

    if (modus == 1 && nach < von) {
        erstes = nach;
        zweites = von;
    }

    pruefe(pthread_mutex_lock(&sperre[erstes]), "pthread_mutex_lock");
    pruefe(pthread_mutex_lock(&sperre[zweites]), "pthread_mutex_lock");
}


void entsperren(int von, int nach)
{
    pruefe(pthread_mutex_unlock(&sperre[von]), "pthread_mutex_unlock");
    pruefe(pthread_mutex_unlock(&sperre[nach]), "pthread_mutex_unlock");
}


// Überweist den Betrag, wenn das Konto gedeckt ist.
// Prüfung und beide Buchungen passieren, während beide Konten gesperrt sind.
// Rückgabe: 1 = ausgeführt, 0 = abgelehnt
int ueberweisen(int von, int nach, long betrag)
{
    int ausgefuehrt = 0;

    sperren(von, nach);

    if (guthaben[von] >= betrag) {
        guthaben[von] -= betrag;
        guthaben[nach] += betrag;
        ausgefuehrt = 1;
    }

    entsperren(von, nach);
    return ausgefuehrt;
}


// Gesamtsumme während laufender Überweisungen:
// alle Konten in fester Reihenfolge sperren, summieren, wieder freigeben
long gesamtsumme(void)
{
    long summe = 0;

    for (int i = 0; i < anzahl_konten; i++) {
        pruefe(pthread_mutex_lock(&sperre[i]), "pthread_mutex_lock");
    }
    for (int i = 0; i < anzahl_konten; i++) {
        summe += guthaben[i];
    }
    for (int i = 0; i < anzahl_konten; i++) {
        pruefe(pthread_mutex_unlock(&sperre[i]), "pthread_mutex_unlock");
    }
    return summe;
}


void *arbeiter(void *argument)
{
    int nummer = *(int *)argument;
    unsigned int seed = nummer + 1;     // eigener Zufallsgenerator, Seed aus der Threadnummer
    long erfolgreich = 0;

    for (int i = 0; i < ueberweisungen_pro_thread; i++) {

        // Zufallsentscheidungen hängen nicht vom Erfolg vorheriger Überweisungen ab
        int von = rand_r(&seed) % anzahl_konten;
        int nach = rand_r(&seed) % (anzahl_konten - 1);
        if (nach >= von) {
            nach++;                     // nach ist immer ein anderes Konto als von
        }
        long betrag = 1 + rand_r(&seed) % 200;

        erfolgreich += ueberweisen(von, nach, betrag);
    }

    erfolge[nummer] = erfolgreich;
    return NULL;
}


int main(int argc, char *argv[])
{
    if (argc != 5) {
        printf("Aufruf: %s modus threads konten ueberweisungen\n", argv[0]);
        return EXIT_FAILURE;
    }

    modus = atoi(argv[1]);
    int anzahl_threads = atoi(argv[2]);
    anzahl_konten = atoi(argv[3]);
    ueberweisungen_pro_thread = atoi(argv[4]);

    if (modus < 1 || modus > 2) {
        printf("Der Modus muss 1 oder 2 sein\n");
        return EXIT_FAILURE;
    }
    if (anzahl_threads < 1 || anzahl_konten < 2 || ueberweisungen_pro_thread < 1) {
        printf("Mindestens 1 Thread, 2 Konten und 1 Ueberweisung\n");
        return EXIT_FAILURE;
    }

    guthaben = malloc(anzahl_konten * sizeof(long));
    sperre = malloc(anzahl_konten * sizeof(pthread_mutex_t));
    erfolge = malloc(anzahl_threads * sizeof(long));
    if (guthaben == NULL || sperre == NULL || erfolge == NULL) {
        printf("Speicher konnte nicht reserviert werden\n");
        return EXIT_FAILURE;
    }

    for (int i = 0; i < anzahl_konten; i++) {
        guthaben[i] = STARTGUTHABEN;
        pruefe(pthread_mutex_init(&sperre[i], NULL), "pthread_mutex_init");
    }
    long erwartete_summe = (long)anzahl_konten * STARTGUTHABEN;

    pthread_t threads[anzahl_threads];
    int nummern[anzahl_threads];

    for (int i = 0; i < anzahl_threads; i++) {
        nummern[i] = i;
        pruefe(pthread_create(&threads[i], NULL, arbeiter, &nummern[i]), "pthread_create");
    }

    // Während die Überweisungen laufen: Gesamtsumme mehrmals konsistent abfragen
    int abweichungen = 0;
    if (modus == 1) {
        for (int k = 0; k < 100; k++) {
            if (gesamtsumme() != erwartete_summe) {
                abweichungen++;
            }
        }
    }

    for (int i = 0; i < anzahl_threads; i++) {
        pruefe(pthread_join(threads[i], NULL), "pthread_join");
    }

    // Invarianten prüfen: Summe erhalten, kein Guthaben negativ
    long summe = 0;
    int negative_konten = 0;
    for (int i = 0; i < anzahl_konten; i++) {
        summe += guthaben[i];
        if (guthaben[i] < 0) {
            negative_konten++;
        }
    }

    long erfolgreich = 0;
    for (int i = 0; i < anzahl_threads; i++) {
        erfolgreich += erfolge[i];
    }

    printf("Gesamtsumme erwartet: %ld\n", erwartete_summe);
    printf("Gesamtsumme am Ende: %ld\n", summe);
    printf("Negative Konten: %d\n", negative_konten);
    printf("Abweichende Zwischensummen: %d\n", abweichungen);
    printf("Erfolgreiche Ueberweisungen: %ld von %ld\n",
           erfolgreich, (long)anzahl_threads * ueberweisungen_pro_thread);

    if (summe == erwartete_summe && negative_konten == 0 && abweichungen == 0) {
        printf("Ergebnis: Invarianten erfuellt\n");
    }
    else {
        printf("Ergebnis: FEHLER, Invariante verletzt\n");
    }

    for (int i = 0; i < anzahl_konten; i++) {
        pruefe(pthread_mutex_destroy(&sperre[i]), "pthread_mutex_destroy");
    }
    free(guthaben);
    free(sperre);
    free(erfolge);

    return EXIT_SUCCESS;
}
