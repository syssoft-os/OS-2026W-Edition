# Übungsblatt 1: Nebenläufigkeit mit POSIX Threads

## Verwendung von KI
Die Aufgaben wurden mit Hilfe von Claude Opus 5.5 gelöst. Dabei habe ich zuerst händisch eine grobe Skizze der Aufgabe implementiert. Diese Skizze umfasst die Kernfunktionalitäten und die wesentlichen Konzepte der Aufgabe. Um diese Skizze herum habe ich dann in einem zweiten Schritt das Experiment und alle nötigen Helfermethoden mit Claude implementiert. Diese Methode hat sich für mich als relativ effektiv herausgestellt, da ich die Grundkonzepte und die Fallstricke der Aufgabenstellung von Hand geübt und gelernt habe ohne mich mit den Feinheiten von C++ rumschlagen zu müssen. Insbesondere Zugriffe auf Variablen haben mich einiges an Nerven gekostet bis ich einigermaßen verstanden habe wie und zu welchem Zweck ich `*` und `&` verwenden kann.

## Build und Ausführung

Benötigt wird ein C++17 Compiler. Alle Executables wurden mit g++ 16.2.0 (MSYS2, UCRT64) auf Windows 11 gebaut. Der Rechner umfasst einen Intel i7 9700K @4.8GHz, 32GB DDR4 Ram sowie eine Nvidia RTX 2080 super. Default Pfade sind relativ zum `ueb_1/src` Ordner.

Build:
```powershell
g++ -O2 -pthread <file>.cpp -o <file>.exe
```

Ausnahme ist Aufgabe 1, die zusätzlich auch ohne `-O2` gebaut wurde (siehe Aufgabe 1): `g++ -pthread a1_counter.cpp -o a1_counter_unoptimized.exe`

Aufgabe 1 bis 3 fragen ohne Argumente die Parameter über stdin ab:

```powershell
.\a1_counter.exe OR .\a1_counter_unoptimized.exe
.\a2_buffer.exe
.\a3_transfers.exe
```

Mit dem Flag `--experiments` werden alle Varianten mit 1, 2, 4, 8 und 16 Threads ausgeführt und das Ergebnis nach `../out/<file>_report.txt` geschrieben. Die weiteren Argumente sind optional: `--experiments [N] [repetitions] [report path]`. `a3_transfers --deadlock` zeigt den Deadlock bei falscher Sperrreihenfolge.

| Exe | Aufgabe | Bedeutung von N | Default N | Default Wiederholungen |
|---|---|---|---|---|
| `a1_counter` | Gemeinsamer Zähler | Erhöhungen pro Thread | 1000000 | 10 |
| `a2_buffer` | Beschränkter Puffer | Items pro Producer (mit einem einzelnen Producer: Threads × N) | 10000 | 10 |
| `a3_transfers` | Kontotransfers | Überweisungsanfragen pro Thread | 10000 | 10 |

Aufgabe 4 und 5 haben keine Eingabe und keine Flags. Sie führen alle Tests und Messungen aus und schreiben das Ergebnis nach `../out/a4_report.txt` bzw. `../out/a5_report.txt`:

```powershell
.\a4_barrier.exe
.\a5_busywaiting.exe
```

## Aufgabe 1: Gemeinsamer Zähler

Für den Gemeinsamen Zähler wurde als erstes eine globale variable `int counter = 0` initialisiert. Für die gesamte Aufgabe bleibt das die einzige Instanz von *counter* wodurch konkurrente Zugriffe möglich werden. Zur Realisierung verschiedener Zugriffe wird für jedes N ein POSIX Thread angelegt. Das Anlegen der Threads erfolgt in einer Schleife. In einer zweiten, separaten Schleife werden die Threads nach ihrer Terminierung eingesammelt. Beim Einsammeln gibt es für den 3. Fall "lokaler Zähler" eine Besonderheit: Das Resultat jedes einzelnen Threads wird sequentiell auf die globale Variable `counter` geschrieben.

Bei der Ausführung der Threads bekommen die Threads je nach Aufgabe unterschiedliche Methoden. Im ungeschützten Fall inkrementieren die Threads gleichzeitig die globale Ressource. Im Mutex Fall wird die globale Ressource geschützt. Dabei ist der Scope so klein wie nur möglich, nämlich nur `counter`, da sonst keine concurrency mehr möglich wäre, wenn z.B. die for-Schleife innerhalb des Mutex stünde. Im lokalen Counter Beispiel wird das concurrency Problem aufgelöst, indem in der parallelen Phase kein Zugriff mehr auf gemeinsame Ressourcen erfolgt. Erst im sequentiellen Teil wird die gemeinsame Ressource geupdated.

Aufgabe 1 wurde ohne `-O2` gebaut, da der Compiler sonst die Schleife der lokalen Zähler ganz durch das Ergebnis ersetzt und nur noch das Erzeugen der Threads gemessen würde. Die ungeschützte Variante ist ab 2 Threads in jedem Lauf falsch, bei 16 Threads z.B. nur 2.421.310 statt 16.000.000. `counter++` besteht aus Lesen, Erhöhen und Schreiben. Laufen zwei Threads dazwischen, überschreibt einer die Erhöhung des anderen. Mit `-O2` wird es noch deutlicher: Dort liest jeder Thread `counter` nur einmal und zählt in einem Register.

Der Mutex ist korrekt, aber teuer: 12 ms mit 1 Thread, 761 ms mit 16 Threads. Die Laufzeit wächst stärker als die Arbeit, da sich alle Threads um denselben Mutex streiten. Die lokalen Zähler brauchen bis 8 Threads konstant etwa 2 ms, da jeder Thread ohne gemeinsame Daten auf einem eigenen Kern zählt. Mit 16 Threads sind es 4,5 ms, da es mehr Threads als Kerne gibt.

## Aufgabe 2: Beschränkter Puffer

Zur Implementierung des beschränkten Puffers wurde eine einfache FIFO Datenstruktur mit `head` und `tail` Pointern erstellt. Dieser Puffer enthält darüber hinaus einen eigenen Mutex und die condition Variablen `notFull` und `notEmpty`. Vor jeder Aktion auf POSIX Threads wird der entsprechende Thread mit `check()` auf seinen Rückgabewert überprüft. Producer warten in `bufferPut`, solange der Puffer voll und noch offen ist, Consumer warten in `bufferTake`, solange er leer und noch offen ist.

Der Main Thread schließt den Puffer erst, nachdem alle Producer eingesammelt wurden. `bufferClose` weckt mit `pthread_cond_broadcast` alle wartenden Consumer, da sonst einige für immer warten würden. Die Consumer entnehmen noch alle restlichen Items und terminieren erst, wenn der Puffer leer ist. Ein Einfügen nach dem Schließen wird einfach abgelehnt, `bufferPut` gibt dann `false` zurück. Jeder Producer erzeugt eigene, eindeutige Kennungen und jeder Consumer merkt sich die entnommenen Kennungen lokal. Nach dem Einsammeln prüft der Main Thread, ob jede Kennung genau einmal entnommen wurde.

Getestet wurde Kapazität eins mit verschiedenen Kombinationen aus Producern und Consumern sowie Kapazität 64. Alle Läufe waren korrekt. Kapazität 64 ist deutlich schneller, da die Threads seltener warten müssen. Mehr Threads bringen keinen Speedup, da alle Zugriffe über denselben Mutex laufen.

## Aufgabe 3: Kontotransfers

Jedes Konto ist ein `Account` mit einer `id`, einem ganzzahligen `balance` und einem eigenen Mutex. Alle Konten liegen im globalen Vektor `bank`. Er wird vor dem Start der Threads einmal angelegt und danach nicht mehr verändert. Jeder Thread erzeugt eine feste Anzahl an Überweisungsvorschlägen mit einem eigenen `mt19937` Generator, dessen Seed `threadId + 1` ist. Sender, Empfänger und Betrag werden in jeder Runde gezogen, egal ob die vorherige Überweisung erfolgreich war.

In `transfer()` werden zuerst beide Konten gesperrt, dann wird geprüft und gebucht. Deckungsprüfung, Abbuchung und Gutschrift bilden so eine geschützte Operation. Eine Überweisung ist nur bei `amount <= balance` erlaubt, daher kann kein Guthaben negativ werden. Gegen Deadlocks wird immer zuerst das Konto mit der kleineren `id` gesperrt, unabhängig davon, wer Sender ist. Weil alle Threads dieselbe globale Reihenfolge einhalten, kann kein Zyklus entstehen, in dem ein Thread A hält und auf B wartet, während ein anderer B hält und auf A wartet.

Mit dem Flag `--deadlock` läuft die absichtlich falsche Variante `transferUnordered()`, die immer zuerst den Sender sperrt. Bei 2 Konten und 4 Threads überweist z.B. ein Thread 0 → 1 und ein anderer 1 → 0. Beide halten je einen Lock und warten endlos auf den anderen.

Nach dem Einsammeln aller Threads prüft der Main Thread die Invarianten: Die Summe aller Guthaben muss `#Konten × 1000` ergeben und kein Konto darf negativ sein. Locks sind dafür nicht mehr nötig, da `pthread_join` alle Schreibzugriffe der Threads sichtbar macht. Für eine konsistente Gesamtübersicht während laufender Transfers sperrt `totalBalanceSnapshot()` alle Konten in derselben `id` Reihenfolge wie `transfer()`, summiert sie und gibt sie wieder frei. Durch die gleiche Reihenfolge entsteht auch hier kein Deadlock, und keine Überweisung ist halb ausgeführt.

Getestet wurde mit 2, 16, 128 und 1024 Konten. Alle Läufe haben die Invarianten erfüllt. Am langsamsten ist der Fall mit 16 Konten, am schnellsten der mit 1024 Konten, wo die Threads nur selten auf dasselbe Konto zugreifen. Mit 2 Konten sperren alle Threads immer dieselben zwei Mutexe in derselben Reihenfolge, sodass die Überweisungen praktisch nacheinander laufen.

## Aufgabe 4: Wiederverwendbare Barriere

Die `Barrier` besteht aus einem Mutex, der Condition `participants`, der festen Teilnehmerzahl `total`, dem Zähler `arrived` und einer Rundennummer `round`. In `barrierWait` merkt sich jeder Thread unter dem Mutex die aktuelle Runde und erhöht `arrived`. Der letzte Thread setzt `arrived` auf 0 zurück, erhöht `round` und weckt mit `pthread_cond_broadcast` alle Wartenden. Alle anderen warten in einer Schleife, solange sich `round` nicht geändert hat.

Die Runden werden über die Rundennummer getrennt und nicht über `arrived`. Ein schneller Thread kann nach dem Öffnen sofort wieder eintreffen und `arrived` für die nächste Runde erhöhen, bevor ein langsamer Thread aufgewacht ist. Der langsame Thread prüft aber nur, ob `round` sich geändert hat, und verlässt die Barriere trotzdem korrekt. Bei nur einem Teilnehmer ist dieser sofort der letzte und wartet nie.

Getestet wird mit vielen kurzen Runden ohne Workload, mit ungleich schnellen Teilnehmern (zufällig 0 bis 100 ms pro Runde) und mit einem einzelnen Teilnehmer. Jeder Thread zählt vor der Barriere `arrivals[r]` hoch und prüft danach, ob alle Teilnehmer der Runde `r` angekommen sind. Ist das nicht der Fall, wird ein Fehler gezählt.

Für die Gitterberechnung gibt es zwei Puffer `bufferA` und `bufferB` mit identischen Grenzen. `src` zeigt auf den Puffer, der gelesen wird, `dst` auf den, der geschrieben wird. Die inneren Zeilen werden in zusammenhängenden Blöcken auf die Threads verteilt. Jeder Thread schreibt nur seine eigenen Zeilen in `dst` und liest nur aus `src`, deshalb ist während der Berechnung kein Lock nötig. Pro Iteration gibt es zwei Barrieren: Nach der ersten sind alle Zeilen geschrieben und Thread 0 vertauscht `src` und `dst`. Die zweite sorgt dafür, dass niemand die nächste Iteration mit den alten Pointern beginnt. Threads ohne eigene Zeilen, z.B. bei Gittergröße 8 mit 16 Threads, nehmen trotzdem an beiden Barrieren teil.

Die Tests der Barriere waren fehlerfrei. Die Berechnung des Gitters wurde mit einer sequentiell berechneten Version verglichen und war in allen Iterationen korrekt. Bei kleinen Gittern (8 und 64) ist die parallele Version deutlich langsamer, da kaum gerechnet wird und die Zeit fast nur aus Threaderzeugung und Barrieren besteht. Jeder weitere Thread macht jede Barriere teurer. Erst bei Größe 1024 lohnt sich die Parallelisierung, mit einem besten Speedup von 2,4 bei 4 Threads. Mit mehr Threads als Kernen (16, 32) sinkt der Speedup wieder, da wartende Teilnehmer oft nicht eingeplant sind.

## Aufgabe 5: Busy Waiting

### Teil A: Spinlock

Der `Spinlock` ist ein `atomic<bool> locked`. `spinLock` ruft `exchange(true)` auf, das den Wert setzt und den alten Wert in einem unteilbaren Schritt zurückgibt. Nur wer `false` zurückbekommt, hat den Lock. Solange er belegt ist, wird nur mit `load()` gelesen, um die Cache Line nicht ständig zu verschieben. `spinUnlock` gibt mit `store(false)` frei. Da `store` als Release und `exchange` als Acquire wirkt, sieht der nächste Thread alle Änderungen am Zähler. Der Test mit dem Zähler aus Aufgabe 1 war immer korrekt.

### Teil B: Spin Barrier

Die `SpinBarrier` funktioniert wie in Aufgabe 4, nur mit `atomic<int> arrived` und `atomic<unsigned long> round` statt Mutex und Condition. Jeder Thread liest zuerst `round` und zählt sich dann mit `fetch_add(1)` hoch. Der letzte setzt `arrived` auf 0 und erhöht danach `round`, die anderen spinnen, bis sich `round` ändert. In umgekehrter Reihenfolge könnte ein Thread die falsche Runde abwarten oder eine Ankunft gelöscht werden.

Alle Atomics nutzen `memory_order_seq_cst`. Damit sehen alle Threads die atomaren Operationen in derselben Reihenfolge, und jede Operation wirkt gleichzeitig als Acquire und Release. So muss man nicht für jede Operation einzeln begründen, welche Ordnung sie braucht. Jeder Thread schreibt seine Zeilen vor dem Anmelden, und wer die neue Runde liest, sieht alle Zeilen und nach der zweiten Barriere auch den Puffertausch.

### Teil C: Vergleich

Verglichen werden Spinlock und Mutex beim Zähler sowie Spin- und blockierende Barriere beim Gitter mit Größe 64 (kurze Phasen) und 1024 (lange Phasen). Bei ungleichmäßiger Arbeit rechnet Thread 0 viermal so viel. Getestet wurde mit 2, 4, 8 und 16 Threads auf 8 Kernen und 8 logischen Prozessoren. Gemessen wurden Wall Time (`CLOCK_MONOTONIC`) und CPU-Zeit (`CLOCK_PROCESS_CPUTIME_ID`), jeweils als Median aus 5 Läufen. Die CPU-Zeit ist unter Windows auf etwa 15,6 ms genau. Alle Ergebnisse waren korrekt.

Der Spinlock ist immer langsamer als der Mutex, bei 8 Threads 1983 ms statt 315 ms. Der Lock ist fast ständig umkämpft, und die Cache Lines wandern dauernd zwischen den Kernen. Die Spin-Barriere ist bis 8 Threads schneller, bei kurzen Phasen deutlich (0,6 statt 16 ms), da kein Thread geweckt werden muss. Bei ungleichmäßiger Arbeit verbraucht sie aber mehr CPU-Zeit, weil alle auf Thread 0 spinnen.

Mit 16 Threads bricht die Spin-Barriere ein (7 bis 9 s statt unter 130 ms). An fast jeder Barriere läuft ein Teilnehmer gerade nicht, und die anderen spinnen permanent. Busy Waiting lohnt sich also nur bei kurzen Wartezeiten und wenn jeder Thread einen eigenen Kern hat.