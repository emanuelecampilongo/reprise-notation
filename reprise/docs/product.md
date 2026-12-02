# Reprise Notation — Base prodotto

## 1. Prodotto e branding

- Base `3185ea2` del PoC. Commit MuseScore e gitlink invariati. Il nome
  macchina `RepriseNotation` e l'organizzazione Qt `Reprise Notation`
  isolano il profilo locale dal profilo MuseScore. I test usano anche
  `--user-data-dir`.
- Splash, icona dell'app e risorse Windows delle partiture dal fork storico.
  `windows_icons.rc` del fork collega gli ICO `MS4_MsczIcon` e `MS4_MscxIcon`
  agli indici 1 e 2. Hanno lo stesso SHA-256 e differiscono dagli asset
  upstream. Lo Store usa i rispettivi PNG a 512 pixel. Il manifesto
  storico preserva Name, Publisher e Application Id. Lo staging Store
  richiede il nome binario indicato nel manifesto.
- Il primo passo della configurazione nativa mostra l'introduzione in
  italiano, riutilizzata dalla finestra Informazioni. Le voci originali
  del menu Aiuto mantengono le condizioni native nel sottomenu MuseScore.
  La barra di stato segue il colore in evidenza. La zona dei comandi
  usa il fondo del tema per mantenere il contrasto delle icone.
- Compilazione incrementale da `F:/Workspace/reprise-modular-poc/baseline`.
  Log `F:/Workspace/reprise-modular-poc/build-product-branding.log`.

La build di branding è riuscita. Il controllo QML e i confronti SHA-256
degli asset sono passati. Il controllo applicazioni di Windows blocca il
binario sull'host. Il collaudo grafico richiede il guest VMware.

## 2. Plugin e preferenze

- La pagina usa il punto di contribuzione generico delle preferenze
  native. Le opzioni del plugin sono in un file separato dal profilo
  nativo, con campi distinti per pannello, pulsante e singole opzioni.
  Il preset vale al primo avvio di un profilo nuovo e su richiesta.
  Il pulsante programma l'applicazione alla conferma con OK.
- Si usano il tema scuro nativo, l'arancione nativo `#CA6100` e
  `setAddAccidentalDotsArticulationsToNextNoteEntered(false)`. La
  terzina riceve `Num+9` al posto della longa e la legatura di valore
  `Num+/` al posto dell'acciaccatura. Restano `9` per la longa,
  `/` per l'acciaccatura e le scorciatoie già presenti sui due comandi.
- Il bundle installato contribuisce la sola voce Informazioni tramite
  le categorie native di Extensions. Smart Slur conserva il suo
  percorso di collaudo separato con `REPRISE_DEV_BUNDLE_DIR`.
- Build incrementale riuscita. Log
  `F:/Workspace/reprise-modular-poc/build-product-preferences-final.log`.
  Restano la verifica in GUI del preset, il reset nativo, la persistenza
  e la prova tasti su tastiera italiana.

## Supporto locale di collaudo

L'ISO `F:/Workspace/reprise-modular-poc/Reprise-Notation-Collaudo-da971a7.iso`
contiene la build dei checkpoint 1 e 2. `Collauda-Reprise.cmd` copia il
runtime nel profilo locale del guest e passa un `--user-data-dir`
dedicato. Il montaggio in sola lettura sull'host ha confermato il launcher,
il manifesto del plugin e l'hash del binario. Il collaudo è affidato
all'utente. VIX ha restituito 3034 per l'accesso interattivo.

Il checkpoint 3 rimane in lavorazione. La bozza dell'operazione musicale
è separata dalla build di prova e richiede ancora compilazione e test sui
confini e sulle partiture collegate prima dell'integrazione con la GUI.

## Correzioni al collaudo nel guest

- `f64a6ec` imposta l'icona dopo la creazione di `QApplication`.
  La build precedente terminava nel guest con `0xC0000409` prima
  dei log Qt. L'utente ha confermato l'avvio dopo la correzione.
- La splash della prima build era rimasta nella cache incrementale
  delle risorse Qt. Il file copiato dal fork storico conservava
  una data precedente all'output di `rcc`. La build seguente
  ha rigenerato `appshell_resources`. Il confronto ha trovato
  tutti i 5762 byte originali della splash Reprise nell'eseguibile
  pubblicato nella cartella di collaudo su `Z:\F`. Il log
  `build-product-splash-fix.log` registra i quattro passaggi
  incrementali e `product-splash-resource-verified.log` contiene
  l'hash del binario consegnato.

## Revisione del benvenuto e delle preferenze

- L'URI di benvenuto apre una sola finestra Reprise. Il percorso di
  avvio salta la scelta iniziale del tema e mantiene l'opzione di
  nascondere il benvenuto. Il preset si applica ai soli profili nuovi.
- Preferenze RepriseNotation è la prima voce. L'host carica
  `extensions/reprise-product/Preferences.qml` dal bundle installato.
  Anche `ToolPanel.qml` e l'icona sono nel bundle. Le modifiche QML
  si vedono dopo aver riavviato l'app. Il contratto C++ e gli edit
  sullo score si compilano ancora.
- Le caselle mostrano lo stato effettivo e conservano lo stato
  salvato delle opzioni subordinate. Il testo nella barra di stato
  è bianco. L'area e la traccia di caricamento seguono l'accento.

## 3. Pannello e Cambia chiave

- Nel core, il dock carica un pannello contribuito e la tavolozza
  accetta un filtro di presentazione. Il filtro nasconde Chiavi
  anche da ricerca e Aggiungi tavolozze senza riscrivere il
  modello delle tavolozze. Il selettore usa il catalogo master.
- Il plugin usa l'hook esistente. Con strumento armato un clic
  semplice sulla battuta conserva la selezione. Il doppio clic
  apre il selettore. Al momento di OK il bridge verifica la
  partitura, lo stato dell'Undo, la battuta e il rigo.
- L'edit usa EditClef in una transazione. Mantiene i cambi al
  confine, applica il tipo scelto ai cambi interni e ripristina
  la coppia delle chiavi effettive dove serve. I casi che non
  riescono a mantenere i confini annullano la transazione.
- `reprise_clef_tests` contiene cinque prove per confine,
  cambi interni, Undo/Redo, parte collegata e ultima battuta.
  Windows Code Integrity blocca l'esecuzione sull'host. La
  cartella di collaudo nel guest include
  `Verifica-Cambia-Chiave.cmd` e la fixture. Restano da verificare
  i risultati nel guest, il pannello effettivamente visibile e
  il ciclo di conferma, annullamento e disattivazione nella GUI.
- I log di build si trovano in `F:/Workspace/reprise-modular-poc`.
  La build finale è registrata in `build-product-review-final.log`.

## Barra orizzontale e selettore a griglia

- Il dock usa una barra nativa orizzontale in alto, con un'identità
  distinta dal precedente pannello laterale. La visibilità viene dal
  provider del plugin, anche quando il contenuto della barra è scaricato.
- Il selettore usa l'ordine della tavolozza Chiavi predefinita e le
  anteprime native con la scala della tavolozza e celle più alte.
  Altro apre le chiavi rimanenti del catalogo compatibili con il rigo.
  Aggiungi alla griglia conserva la chiave fra le principali dopo
  l'OK. I nomi sono nei tooltip e nei metadati di accessibilità.
- La build incrementale è in `build-product-clef-picker.log`.
  La verifica delle anteprime e della posizione della barra resta
  al collaudo grafico nel guest. I contratti di edit e Undo restano
  quelli del checkpoint 3.

## Build 0.1.5 e selettore nello stile tavolozza

- La versione di Reprise parte da `0.1.5`. Il target
  `MuseScoreStudio` prepara il numero prima della compilazione e
  lo registra dopo il link riuscito. Nella stessa directory di
  build il successivo numero è `0.1.6`. La versione dell'engine
  MuseScore resta separata. Il numero Reprise è nella splash e in
  Informazioni su RepriseNotation.
- La barra usa il pulsante nativo, l'icona originale tinta dal
  tema e il testo su due righe. Il selettore QML usa i controlli
  tavolozza per celle, anteprime e tooltip. Altro è un popup
  separato che lascia visibile la griglia principale.
- Il QML del selettore è installato accanto a ToolPanel.qml.
  Il modello C++ espone il catalogo nativo e conferma l'edit
  dopo la stessa rivalidazione della partitura del checkpoint 3.
- Il contatore è stato provato su due build simulate, da 0.1.5
  a 0.1.6. I log della ripresa sono in
  `F:/Workspace/reprise-modular-poc/build-product-0.1.5-native.log`.

## Build 0.1.6 e chiusura del selettore

- Il log del guest 0.1.5 registra `0xc0000409` in
  `ucrtbase.dll` alla chiusura del selettore. Il dialogo
  ora usa il lifecycle di Interactive e la conferma viene
  rivalidata ed eseguita dopo l'evento di chiusura.
- La finestra ha dimensioni determinate dal contenuto.
  Altro è una cella della griglia. Il menu contestuale riusa
  il dialogo nativo delle proprietà e sposta le chiavi rimosse
  in Altro. Le personalizzazioni sono nel profilo Reprise.
- La barra è ordinata sopra Inserimento note e il pulsante
  riserva spazio per l'intera etichetta su due righe.
- Build in `build-product-0.1.6.log`. Restano il collaudo
  di apertura e chiusura nel guest e il riscontro a schermo.

## Build 0.1.7 e apertura del selettore

Il gestore nativo delle finestre antepone `qrc:/qml/` ai
dialoghi registrati senza modulo. Reprise registra un contenitore
in quella risorsa e carica il selettore QML dal bundle locale.
Il percorso è verificato dall'output di `rcc --list-mapping`;
la GUI nel guest resta da collaudare. Log `build-product-0.1.7.log`.

## Build 0.1.8 e uso di Cambia chiave

- Cambia chiave chiude l'inserimento note e l'eventuale modifica
  dell'elemento. L'avvio di uno dei due, Esc e il cambio di
  partitura disattivano lo strumento. Le scorciatoie native
  di selezione restano disponibili.
- Il trascinamento riordina le chiavi nella griglia principale.
  Ordine, appartenenza alla griglia e proprietà delle celle si
  salvano nel profilo Reprise. Annulla lascia intatta la partitura.
- Build incrementale riuscita in `build-product-0.1.8.log`.
  Lint QML riuscito con avvisi sui contesti dinamici. Il test
  offscreen dei gestori QML ha verificato il rilascio su una
  cella diversa e sulla cella di origine. Log
  `qmllint-product-0.1.8.log` e `qmltest-product-0.1.8.log`.
  I test C++ sono bloccati sul desktop dal controllo applicazioni.
  Restano da verificare nel guest i passaggi tra strumenti,
  Esc e la persistenza dell'ordine dopo la riapertura.

## Build 0.1.9 e riordino con anteprima

- I clic singoli passano al gestore nativo della partitura.
  Il doppio clic apre il selettore sul rigo cliccato e in
  modalità Finale rivalida l'intervallo precedente al primo clic.
- Entrambe le griglie mostrano l'icona trascinata, la cella di
  destinazione e lo spostamento delle altre chiavi. Gli ordini
  si salvano separatamente nel profilo Reprise. Il rilascio
  fuori griglia lascia l'ordine invariato.
- Build incrementale e analisi QML riuscite. Il test QML offscreen
  ha verificato anteprima e rilascio nelle due griglie e il rilascio
  fuori griglia. Log `build-product-0.1.9.log`,
  `qmllint-product-0.1.9.log` e `qmltest-product-0.1.9.log`.
  La selezione delle battute e il doppio clic in modalità Finale
  restano da verificare nella GUI del guest.

## Build 0.1.11 e Cambia tonalità

- Cambia tonalità usa l'icona originale di Reprise, con sagome
  dal font Leland, e le armature della tavolozza nativa. Condivide
  con Cambia chiave la selezione nativa, l'esclusione tra strumenti e
  l'annullamento del dialogo.
- Le opzioni sono nel profilo del plugin. Il filtro nasconde la
  tavolozza Armature di chiave preservandone le personalizzazioni.
  I bequadri usano lo stile della partitura corrente. La doppia
  stanghetta sostituisce le stanghette semplici compatibili,
  lasciando intatte le ripetizioni e le altre stanghette speciali.
- Il cambio si applica ai righi non percussivi della partitura
  aperta e ai righi collegati. In modalità Finale un intervallo
  esplicito limita l'edit. Altrimenti la successiva armatura
  esistente definisce il limite oppure si arriva a fine partitura.
  L'operazione conserva l'armatura al confine e ripristina quella
  effettiva dove serve.
- Il trasporto facoltativo usa il motore nativo Alla tonalità,
  Più vicino, con le note e i simboli di accordo nell'intervallo.
  Un'estensione generica di Transpose accetta un intervallo esplicito
  senza cambiare selezione o filtri. Armature, trasporto e opzioni
  grafiche condividono un Undo. I casi in cui il trasporto spezzerebbe
  la coerenza di una legatura di valore al confine vengono respinti.
- Build dell'app riuscita. L'analisi QML e i test offscreen hanno
  verificato la gerarchia delle opzioni, il controllo del trasporto
  e il riordino di Cambia chiave. Log `build-product-0.1.11.log`,
  `qmllint-product-0.1.10.log`, `qmltest-key-controls-0.1.10.log`
  e `qmltest-product-0.1.10.log` in `F:/Workspace/reprise-modular-poc`.
  Le prove C++ di confine e Undo compilano. Il controllo applicazioni
  ne blocca l'esecuzione sull'host e VIX non vede un guest acceso.
  Restano da verificare la GUI e l'edit musicale nel guest.
  Log `gtest-product-0.1.11.log`.

## Build 0.1.12 e Cambia indicazioni metriche

- I pulsanti inattivi usano lo sfondo trasparente della barra
  nativa. Cambia tonalità presenta quattro colonne e riserva una
  riga al trasporto. Il motore nativo può usare la tonalità di base
  anche quando la partitura sorgente è senza armatura.
- Cambia indicazioni metriche è esclusivo con gli altri strumenti.
  Le preferenze controllano il pulsante, la visibilità della
  tavolozza nativa e il comportamento Finale. Il selettore legge
  la tavolozza dell'utente, usa il catalogo nativo per Altro e
  apre l'editor nativo per creare una nuova indicazione. Le voci
  aggiunte nel selettore si salvano nel profilo Reprise.
- Il cambio metrico globale usa EditTimeSig. Fuori da un intervallo
  esplicito segue la riscrittura nativa. In modalità Finale un
  intervallo esplicito deve poter essere riscritto in battute intere.
  La durata e la battuta successiva devono restare allo stesso tick.
  Il selettore respinge gli intervalli con cambi metrici interni,
  durate irregolari, sezioni interne o indicazioni locali quando
  dovrebbero essere riscritti come blocco unico.
- L'analisi QML e i test offscreen verificano le quattro colonne,
  il comando per aprire l'editor, la gerarchia e lo sfondo dei
  pulsanti. Log `qmllint-product-0.1.12.log` e
  `qmltest-product-0.1.12.log`. I test musicali compilano e
  il controllo applicazioni ne blocca l'esecuzione sull'host.
  VIX non vede un guest acceso. Restano da verificare editor,
  trasporto e Undo nella GUI del guest.

## Build 0.1.13 e personalizzazione dei selettori

- Cambia tonalità e Cambia indicazioni metriche riusano
  l'anteprima del riordino di Cambia chiave. Il menu contestuale
  apre le proprietà native della cella. In Indicazioni metriche
  Elimina sposta una voce dalla griglia principale in Altro.
  Ordine e proprietà si salvano nel profilo Reprise.
- La griglia metrica iniziale mostra 2/4, 3/4, 4/4, C, 3/8,
  6/8, 9/8, 12/8, 2/2, C tagliato e 3/2. Altro contiene il
  resto del catalogo, le indicazioni dell'utente eventualmente
  presenti nella tavolozza nativa e il pulsante di creazione.
  Le voci già aggiunte esplicitamente in Reprise si conservano.
- La casella del trasporto conserva lo stato nel dialogo e
  lo passa al modello alla conferma. La validazione si applica
  al pulsante OK quando il trasporto è richiesto. Per un rigo
  non percussivo senza una tonalità sorgente, il motore nativo
  usa Do come riferimento.
- I test QML offscreen coprono il clic sulla casella e sul testo,
  il riordino nelle due griglie e i comandi dei menu contestuali.
  Log `qmltest-transpose-mouse-0.1.13.log`,
  `qmltest-grid-0.1.13.log` e `qmllint-product-0.1.13.log`.
  Le prove musicali compilano. Il controllo applicazioni ne
  blocca l'esecuzione sull'host e VIX non vede un guest acceso.

## Contratti interni e modifiche al bundle

| Contratto | Cosa permette al modulo |
| --- | --- |
| `INotationViewInputHookProvider` e `INotationViewInputHook` | Instanziare un gestore per vista, ricevere gli eventi, consumare un gesto e chiuderlo quando la vista perde la cattura. La selezione ordinaria continua attraverso il gestore nativo. |
| `INotationToolPanelProvider` | Fornire URL QML, titolo e visibilità della barra orizzontale e del pannello laterale nella pagina Partitura. Il provider riceve la chiusura del pannello. |
| `IPreferencesPageProvider` | Contribuire una pagina con identificatore, titolo, icona e URL. Il loader delle preferenze accetta anche il file QML del bundle locale. |
| `IPaletteVisibilityFilter` | Sospendere la visibilità di tavolozze e singoli elementi conservando il modello e le modifiche dell'utente. Il modulo può reagire all'applicazione nativa di una cella. |
| Overload `Transpose::transpose` con `Selection` e `SelectionFilter` espliciti | Eseguire il trasporto nativo in un intervallo fornito dal chiamante e nella transazione corrente, conservando la selezione a schermo e i filtri dell'utente. |
| `Reprise.Product 1.0` | `PreferencesModel` carica e salva le opzioni esposte e riapplica il preset. `ClefToolModel` espone gli stati dei pulsanti, le azioni e il modello del selettore per Chiave, Tonalità e Indicazioni metriche. |

Il selettore usa la rotta interna `musescore://reprise/clefpicker`.
Il comando `command://app/about-reprise` apre la finestra prodotto
`musescore://about/reprise`. Il PoC separato Smart Slur espone
`MuseApi.RepriseTools.toggle(script)` e le operazioni di
`GestureHost` per cattura, anteprima e conferma della legatura.

I file seguenti sono installati in `extensions/reprise-product`,
rispetto alla directory delle risorse dell'app. Si possono sostituire
e provare dopo aver riavviato Reprise.

| File esterno | Modifiche possibili con l'eseguibile attuale |
| --- | --- |
| `Preferences.qml` | Etichette, ordine, disposizione e condizioni dei controlli che usano le opzioni già esposte. |
| `ToolPanel.qml` e le tre icone SVG | Aspetto della barra, ordine, icone, testi e collegamenti alle azioni già esposte. |
| `SmartShapePanel.qml` e `smart_shape.svg` | Disposizione del pannello Smart Shape e icona del pulsante. |
| `ClefPicker.qml` | Aspetto dei tre selettori, griglie, anteprima del trascinamento, menu e disposizione dei controlli che usano i modelli esistenti. |
| `About.qml` e `manifest.json` | Contenuto della finestra Informazioni del plugin, etichette e metadati del bundle. |

Le scelte esposte nelle preferenze, l'ordine e le proprietà delle
celle si aggiornano anche dall'interfaccia. Smart Slur permette
di aggiornare `gesture.js` e `toolbar.js` nel bundle di sviluppo,
con il bridge sperimentale già presente nell'eseguibile.

Nuovi contratti, ulteriori chiavi di preferenza persistenti, preset
iniziale, logica musicale, fonti dei cataloghi e hook di input
richiedono una build incrementale. La richiedono anche le risorse
incorporate, tra cui status bar, splash, benvenuto, finestra
Informazioni del prodotto e contenitore del selettore.

La build 0.1.14 usa per il testo informativo della status bar il
font del controllo Spazio di lavoro e il colore standard del
tema. Build incrementale e analisi QML riuscite. Resta il confronto
visivo in tema chiaro e scuro nella VM. Log `build-product-0.1.14.log`
e `qmllint-product-0.1.14.log`.

## Smart Shape

Il pannello laterale usa il docking e la griglia delle tavolozze
native. Il provider della barra può ora contribuire anche un
pannello laterale e ricevere la notifica di chiusura. Il suo
modello ha due tavolozze indipendenti, inizializzate con i 26
preset Linee e Arpeggi nell'ordine concordato. La selezione di
una cella attiva lo strumento. Il trascinamento usa un formato
privato accettato dal pannello per il riordino e il trasferimento
fra le griglie. Elimina sposta le celle principali in Altro.
La rimozione da Altro resta limitata al pannello Smart Shape.
Ordine, proprietà e ultimo strumento vivono nel profilo Reprise.

Il filtro delle tavolozze ora può valutare anche le celle. Usa
la stessa classificazione del catalogo, sui tipi e sulle
proprietà native, anche per ricerca e riquadri Altro. Il filtro
agisce sui modelli di visualizzazione. La riapplicazione del
preset conserva le preferenze facoltative già salvate. Un profilo
nuovo abilita Smart Shape, occultamento e aggancio.

Il gestore riceve il doppio clic nativo e convalida documento,
intervallo e ancoraggi anche al rilascio. Riusa la capability
`NotationAnchors` del bridge e i servizi `EditSlur`,
`EditSpanner` e `Score::dragPosition`. La legatura richiede
accordi o pause reali, il glissando richiede due note e le
linee usano posizioni ritmiche o offset grafici. Gli estremi
devono appartenere allo stesso rigo. I ritmi disponibili in una
battuta vuota dipendono dagli ancoraggi nativi presenti. Alt
durante il trascinamento inverte l'aggancio facoltativo delle
linee. La guida di anteprima è transitoria e schematica. Il
rilascio valido inserisce un elemento nativo con una transazione
Undo, incluso l'eventuale offset grafico.

Nel checkpoint 0.1.15 la verifica del sorgente conferma
26 identità e il relativo ordine. Il test QML offscreen copre
la gerarchia delle preferenze e la sincronizzazione del dock.
Log `smart-shape-catalog-0.1.15.log`,
`qmltest-product-0.1.15.log` e `build-product-0.1.15.log`.

La stessa build aggiorna il testo di Benvenuti in Reprise
Notation con due paragrafi e la formattazione richiesta.
Il confronto con il testo originale è in
`welcome-product-0.1.15.log`.

### Collaudo nel guest

1. In una partitura di prova, aprire Smart Shape e controllare
   il catalogo principale e Altro. Selezionare celle con una
   nota già selezionata e verificare che lo storico rimanga
   fermo. Riordinare, spostare e modificare una cella, quindi
   riaprire Reprise per controllare la persistenza.
2. Eseguire doppio clic e trascinare durante il secondo clic.
   Provare le varianti del catalogo, due inserimenti di seguito,
   pause e voci multiple, percorsi su più sistemi e pagine,
   zoom, scorrimento e Alt. Verificare annullamento, Undo/Redo,
   maniglie native e riapertura di una copia della partitura.
3. Provare Esc durante il gesto e poi fuori dal gesto, chiusura
   del dock, cambio di documento, riproduzione, inserimento note
   e gli altri pulsanti Reprise. In un workspace di prova,
   controllare il ripristino delle celle native, anche duplicate,
   e verificare che la personalizzazione di Smart Shape rimanga
   indipendente dalle tavolozze native.

Il dock Smart Shape si apre con il comando nativo di docking,
che lo aggiunge alle schede disponibili nella stessa area di
Tavolozze, Layout e Proprietà. Il popup Altro usa il pulsante
come riferimento geometrico. Aggiungi a Smart Shape sposta
le celle selezionate nella griglia principale.

Automation, Diagnostiche, Attrezzi di sviluppo e la modalità
di visualizzazione flottante sperimentale sono riservati alle
sessioni avviate con `REPRISE_SHOW_DEVELOPMENT_UI=1`. I controlli
nativi che richiedono la modalità sviluppatore continuano a
rispettarne lo stato.

## Preparazione della versione 1.2.0

La build di prova usa la versione applicativa 1.2.0 e un profilo
dedicato. Il pacchetto Microsoft Store x64 usa la versione registrata
dalla build completata e aggiunge il quarto componente richiesto
dallo Store, ottenendo 1.2.0.0. L'identità Store è conservata.

Da 1.2.1, Elimina nella griglia principale di Smart Shape sposta
lo strumento in Altro. Da Altro si può riordinare, aprire Proprietà
o riportare lo strumento nella griglia principale. Gli strumenti
mancanti nei profili precedenti ricompaiono in fondo ad Altro.
