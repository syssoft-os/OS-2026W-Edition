#include <stdio.h>
#include <stdbool.h>
#include <pthread.h>
#include <stdlib.h>
#include <stdarg.h>

/* Ausgabeformat
[Produzent p] legt ab:  K<kennung>=<wert>   -> Produzent p hat ein Element eingefügt
[Konsument k] entnimmt: K<kennung>=<wert>   -> Konsument k hat ein Element entnommen
              Puffer: [ K0=2 | ---- ]       -> Inhalt aller Plätze danach, ---- = leer
                       H/T                  -> H = head (nächste Schreibposition)
                                               T = tail (nächste Leseposition)
*/

#define LEER -1   // Kennung für einen freien Platz

FILE *ausgabe;   // Datei, in die die Ergebnisse zusätzlich geschrieben werden

// schreibt gleichzeitig auf die Konsole und in die Ergebnisdatei
void ausgeben(const char *format, ...){
    va_list args;

    va_start(args, format);
    vprintf(format, args);
    va_end(args);

    va_start(args, format);
    vfprintf(ausgabe, format, args);
    va_end(args);
}

typedef struct {
    int kennung;
    int wert;
} Element;

typedef struct {
    Element *data;
    int kapazitaet;
    int head;   // nächste Schreibposition
    int tail;   // nächste Leseposition
    int count;  // aktuelle Anzahl Elemente
    bool closed;
    pthread_mutex_t lock;
    pthread_cond_t nicht_voll;   // Signal an Produzenten
    pthread_cond_t nicht_leer;   // Signal an Konsumenten
    int *gesehen;                // gesehen[kennung] = wie oft entnommen
    bool ausfuehrlich;           // Pufferzustand bei jeder Aktion ausgeben?
} RingBuffer;

typedef struct {
    RingBuffer *rb;
    int id;
    int anzahl;   // Elemente pro Produzent
} ProdArgs;

typedef struct {
    RingBuffer *rb;
    int id;
} ConsArgs;

// initialisieren
void rb_init(RingBuffer *rb, int kapazitaet, int anzahl_elemente){
    rb->kapazitaet = kapazitaet;
    rb->data = malloc(kapazitaet * sizeof(Element));
    rb->head = 0;
    rb->tail = 0;
    rb->count = 0;
    rb->closed = false;
    for (int i = 0; i < rb->kapazitaet; i++){
        rb->data[i].kennung = LEER;
        rb->data[i].wert = 0;
    }
    pthread_mutex_init(&rb->lock, NULL);
    pthread_cond_init(&rb->nicht_voll, NULL);
    pthread_cond_init(&rb->nicht_leer, NULL);
    rb->gesehen = calloc(anzahl_elemente, sizeof(int));
    rb->ausfuehrlich = (anzahl_elemente <= 20);   // bei vielen Elementen nur Zusammenfassung
}

// speicher freigeben
void rb_free(RingBuffer *rb){
    free(rb->data);
    free(rb->gesehen);
    pthread_mutex_destroy(&rb->lock);
    pthread_cond_destroy(&rb->nicht_voll);
    pthread_cond_destroy(&rb->nicht_leer);
}

// Pufferzustand ausgeben (Aufrufer muss lock halten)
void rb_print(RingBuffer *rb){
    // Zeile 1: Inhalt der Plätze
    ausgeben("              Puffer: [");
    for (int i = 0; i < rb->kapazitaet; i++){
        if (rb->data[i].kennung == LEER) {
            ausgeben(" ---- ");
        } else {
            ausgeben(" K%d=%-2d", rb->data[i].kennung, rb->data[i].wert);
        }
        ausgeben(i < rb->kapazitaet-1 ? "|" : "");
    }
    ausgeben("]  (%d/%d belegt)\n", rb->count, rb->kapazitaet);

    // Zeile 2: Markierung von head (H) und tail (T)
    ausgeben("                       ");
    for (int i = 0; i < rb->kapazitaet; i++){
        if (i == rb->head && i == rb->tail) ausgeben("  H/T  ");
        else if (i == rb->head)             ausgeben("   H   ");
        else if (i == rb->tail)             ausgeben("   T   ");
        else                                ausgeben("       ");
    }
    ausgeben("\n");
}

// element hinzufügen
// blockiert, solange der Puffer voll ist
// Festlegung: nach dem Schließen wird nichts mehr eingefügt -> Rückgabe false
bool rb_push(RingBuffer *rb, Element value, int prod_id){
    pthread_mutex_lock(&rb->lock);
    while (rb->count == rb->kapazitaet && !rb->closed){
        pthread_cond_wait(&rb->nicht_voll, &rb->lock);
    }
    if (rb->closed){
        pthread_mutex_unlock(&rb->lock);
        return false;
    }

    // Element ablegen und Größe anpassen
    rb->data[rb->head] = value;
    rb->count += 1;
    // Head verschieben
    if (rb->head == rb->kapazitaet-1) {
        rb->head = 0;
    } else {
        rb->head += 1;
    }
    if (rb->ausfuehrlich){
        ausgeben("[Produzent %d] legt ab:  K%d=%d\n", prod_id, value.kennung, value.wert);
        rb_print(rb);
    }

    pthread_cond_signal(&rb->nicht_leer);
    pthread_mutex_unlock(&rb->lock);
    return true;
}

// element entfernen
// blockiert, solange der Puffer leer und nicht geschlossen ist
// Rückgabe false: Puffer geschlossen und leer -> Konsument soll terminieren
bool rb_pop(RingBuffer *rb, int kons_id){
    pthread_mutex_lock(&rb->lock);
    while (rb->count == 0 && !rb->closed){
        pthread_cond_wait(&rb->nicht_leer, &rb->lock);
    }
    if (rb->count == 0){   // hier gilt: geschlossen und leer
        pthread_mutex_unlock(&rb->lock);
        return false;
    }

    Element e = rb->data[rb->tail];
    // lese und entferne objekt
    rb->data[rb->tail].kennung = LEER;
    rb->data[rb->tail].wert = 0;
    rb->count -= 1;

    // verschiebe tail
    if (rb->tail == rb->kapazitaet-1) {
        rb->tail = 0;
    } else {
        rb->tail += 1;
    }
    // Objekt als gesehen deklarieren
    rb->gesehen[e.kennung] += 1;

    if (rb->ausfuehrlich){
        ausgeben("[Konsument %d] entnimmt: K%d=%d\n", kons_id, e.kennung, e.wert);
        rb_print(rb);
    }

    pthread_cond_signal(&rb->nicht_voll);
    pthread_mutex_unlock(&rb->lock);
    return true;
}

// puffer schließen und alle wartenden Threads wecken
void rb_close(RingBuffer *rb){
    pthread_mutex_lock(&rb->lock);
    rb->closed = true;
    ausgeben("[main]        Puffer geschlossen\n");
    pthread_cond_broadcast(&rb->nicht_leer);
    pthread_cond_broadcast(&rb->nicht_voll);
    pthread_mutex_unlock(&rb->lock);
}


void *produzent(void *arg){
    ProdArgs *a = arg;
    for (int i = 0; i < a->anzahl; i++){
        // eindeutige Kennung: Produzent p erzeugt p*M ... p*M + M-1
        Element e;
        e.kennung = a->id * a->anzahl + i;
        e.wert = e.kennung * 2;
        rb_push(a->rb, e, a->id);
    }
    return NULL;
}

void *konsument(void *arg){
    ConsArgs *a = arg;
    while (rb_pop(a->rb, a->id)) {
        // weiter entnehmen, bis Puffer geschlossen und leer
    }
    return NULL;
}

// prüft, ob jedes Element genau einmal entnommen wurde
bool pruefe_genau_einmal(RingBuffer *rb, int anzahl_elemente){
    bool ok = true;
    for (int k = 0; k < anzahl_elemente; k++){
        if (rb->gesehen[k] != 1){
            ausgeben("FEHLER: K%d wurde %d-mal entnommen\n", k, rb->gesehen[k]);
            ok = false;
        }
    }
    return ok;
}

bool testlauf(int kapazitaet, int anzahl_prod, int anzahl_kons, int elemente_pro_prod){
    ausgeben("\n===== Testlauf: Kapazität %d, %d Produzent(en), %d Konsument(en), %d Element(e) pro Produzent =====\n",
           kapazitaet, anzahl_prod, anzahl_kons, elemente_pro_prod);

    int anzahl_elemente = anzahl_prod * elemente_pro_prod;
    RingBuffer rb;
    rb_init(&rb, kapazitaet, anzahl_elemente);

    pthread_t prod_threads[anzahl_prod];
    pthread_t kons_threads[anzahl_kons];
    ProdArgs pargs[anzahl_prod];
    ConsArgs cargs[anzahl_kons];

    for (int i = 0; i < anzahl_kons; i++){
        cargs[i] = (ConsArgs){ &rb, i };
        pthread_create(&kons_threads[i], NULL, konsument, &cargs[i]);
    }
    for (int i = 0; i < anzahl_prod; i++){
        pargs[i] = (ProdArgs){ &rb, i, elemente_pro_prod };
        pthread_create(&prod_threads[i], NULL, produzent, &pargs[i]);
    }

    // erst wenn alle Produzenten fertig sind, wird geschlossen
    for (int i = 0; i < anzahl_prod; i++){
        pthread_join(prod_threads[i], NULL);
    }
    rb_close(&rb);

    // Einfügeversuch nach dem Schließen
    Element spaet = { -1, -1 };
    bool eingefuegt = rb_push(&rb, spaet, -1);
    ausgeben("[main]        Einfügen nach Schließen: %s\n",
           eingefuegt ? "angenommen" : "abgelehnt");

    for (int i = 0; i < anzahl_kons; i++){
        pthread_join(kons_threads[i], NULL);
    }

    bool ok = pruefe_genau_einmal(&rb, anzahl_elemente) && !eingefuegt;
    ausgeben("Ergebnis: %s (%d Elemente erzeugt)\n",
           ok ? "OK, jedes Element genau einmal entnommen" : "FEHLER", anzahl_elemente);

    rb_free(&rb);
    return ok;
}

int main(void) {
    ausgabe = fopen("ergebnisse.txt", "w");
    if (ausgabe == NULL){
        perror("Ergebnisdatei konnte nicht geöffnet werden");
        return 1;
    }

    // {Kapazität, Produzenten, Konsumenten, Elemente pro Produzent}
    int tests[][4] = {
        // Kapazität 1
        {1, 1, 1,    3},
        {1, 2, 2,    3},
        {1, 4, 1,    2},
        {1, 1, 4,    4},
        {1, 4, 4, 1000},
        // weitere Kapazitäten
        {2, 2, 2,    3},
        {3, 2, 3,    5},
        {4, 1, 1,    3},
        {4, 3, 2,    3},
        {8, 8, 2,  500},
        {16, 2, 8, 2000},
        // Randfälle
        {4, 2, 2,    0},   // keine Elemente
        {10, 1, 1,   5},   // Kapazität größer als Elementanzahl
    };
    int anzahl_tests = sizeof(tests) / sizeof(tests[0]);

    int bestanden = 0;
    for (int i = 0; i < anzahl_tests; i++){
        if (testlauf(tests[i][0], tests[i][1], tests[i][2], tests[i][3])){
            bestanden++;
        }
    }
    ausgeben("\n===== %d von %d Testläufen bestanden =====\n", bestanden, anzahl_tests);

    fclose(ausgabe);
    return 0;
}