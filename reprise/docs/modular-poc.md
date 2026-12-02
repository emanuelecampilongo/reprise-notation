# Reprise Notation — PoC modulare

## Revisione e isolamento

Il checkout sperimentale è in `F:\Projects\reprise-modular-poc`, sul branch
`codex/musescore5-modular-poc`. Il remote `upstream` punta a
[MuseScore](https://github.com/musescore/MuseScore). Il checkout storico
`F:\Projects\reprise-notation` era su `main` a
`c53ab2b9f4faf36c863c23b2fb413ef283b83b7e` con 21 file modificati e un file
non tracciato.

| Componente | Revisione fissata |
| --- | --- |
| MuseScore Studio 5.0.0 | [`f9d465aa806cb800fea5d2540886e43576e16c59`](https://github.com/musescore/MuseScore/commit/f9d465aa806cb800fea5d2540886e43576e16c59) |
| `muse` | `ec2eb0d5cb70a889fbd530856f4bfc3cca1b7aef` |
| `muse_deps` | `4dc7c4db3a6156cbf09738815b5768e77f0cc603` |

La revisione, selezionata per questo esperimento, include `EditSlur` con
anchor espliciti, i comandi tipizzati e la gestione delle sessioni Extensions.
Il lock di `muse_deps` identifica i pacchetti binari per Windows x64. La build
usa i due gitlink originali. La ricerca dei report nelle directory locali
pertinenti non ha restituito copie disponibili.

## Baseline Windows

L'ambiente è Windows 11 x64 con MSVC 19.51.36260.0, CMake 4.3.1-msvc1,
Ninja 1.13.2 di Visual Studio 2026 e Qt 6.10.2 già installato in
`F:\_AI\Tools\Qt`. La configurazione CMake `app`, `dev`, `Release`
con test abilitati è riuscita sulla revisione upstream. La sorgente compilata
per questa fase coincide con quella del commit fissato. I log e gli output
sono sotto `F:\Workspace\reprise-modular-poc`.

Da un prompt Visual Studio x64 con CMake e Ninja disponibili:

```powershell
$source = 'F:/Projects/reprise-modular-poc'
$root = 'F:/Workspace/reprise-modular-poc'
cmake -S $source -B "$root/baseline" -G Ninja `
  -DCMAKE_PREFIX_PATH=F:/_AI/Tools/Qt -DCMAKE_BUILD_TYPE=Release `
  "-DCMAKE_INSTALL_PREFIX=$root/install-baseline" "-DEXTDEPS_CACHE=$root/deps" `
  -DMUSESCORE_REVISION=f9d465aa806cb800fea5d2540886e43576e16c59 `
  -DMUE_DOWNLOAD_SOUNDFONT=OFF -DMUE_INSTALL_SOUNDFONT=OFF `
  -DMUSE_MODULE_UPDATE=OFF -DMUSE_ENABLE_UNIT_TESTS=ON
cmake --build "$root/baseline" --parallel 4 --target MuseScoreStudio notationscene_qml_tests engraving_tests
cmake --build "$root/baseline" --parallel 4 --target translations
cmake --install "$root/baseline"
```

La compilazione e l'installazione della baseline sono riuscite. Il
deployment Qt 6.10.2 è stato eseguito con `windeployqt --release
--no-translations --no-compiler-runtime` e due radici QML, `src` e
`muse/framework`. Per l'avvio in isolamento usare `--user-data-dir` con una nuova directory
sotto `F:\Workspace\reprise-modular-poc`. Il flag è gestito da
`CommandLineParser`. Il collaudo richiede anche le DLL Qt e delle dipendenze
native sul percorso di caricamento. Il soundfont e gli aggiornamenti automatici
sono esclusi dalla configurazione sperimentale. La validazione del playback e
del pacchetto Store rimane fuori da questa baseline.

Il binario baseline ha confermato il commit con `--long-version`. In
modalità Qt offscreen è rimasto attivo dopo la richiesta di apertura di
`src/engraving/tests/slur_data/addSlurs.mscx`. I 23 test mirati eseguiti
sull'host sono passati. `Engraving_SlurTests.*` conta 11 test e
`NotationViewInputControllerTests.*` ne conta 12, con un test di zoom
disattivato a monte. Gli esiti XML sono `engraving-baseline.xml` e
`notation-input-baseline.xml`. Il layout della finestra richiede un
riscontro visivo.

Windows Code Integrity ha bloccato un eseguibile diagnostico di CMake
(evento 3077). I binari MuseScore e GoogleTest effettivi hanno superato
l'avvio sull'host. Una copia dei binari baseline con runtime e fixture
è sotto `baseline-media`. Il supporto di collaudo
`Reprise-Baseline-f9d465a.iso` include i medesimi file per il guest VMware.

## Evidenze dal codice e decisioni proposte

| Capacità | Evidenza alla revisione fissata | Uso proposto |
| --- | --- | --- |
| Input e coordinate | `AbstractNotationPaintView` inoltra gli eventi Qt a `NotationViewInputController`. `IControlledView` ha `toLogical`, `fromLogical` e `scheduleRedraw`. | Delega opzionale prima che il controller modifichi selezione o drag. Una sequenza appartiene a chi ha gestito la pressione fino al rilascio o alla perdita della cattura. |
| Hit test | `INotationInteraction` espone `hitElement`, `hitElements` e `hitStaff`. | Riutilizzare l'hit test e convertire note e accordi in anchor opachi limitati al gesto. Rivalidare sul modello attivo al rilascio. |
| Riferimenti | `EIDRegister` rimuove le registrazioni quando gli oggetti vengono distrutti. | La risoluzione di un EID è insufficiente per stabilire l'appartenenza allo score attivo. L'Undo può trattenere oggetti rimossi. Invalidare anche in caso di mutazione e cambio di partitura. |
| Preview | `AbstractNotationPaintView::paint` disegna nella pipeline della vista, che ha già trasformazioni e invalidazione. | Valutare un singolo percorso temporaneo nello spazio logico. Limitare il primo collaudo allo stesso sistema e cancellare la preview in ogni uscita dal gesto. |
| Operazione musicale | `EditSlur::addSlur` accetta due `EngravingItem` e una `Transaction`. Il chiamante nativo `NotationInteraction::doAddSlur` gestisce anche la selezione. | Usare l'operazione di engraving nella transazione di `INotationUndoStack`. Passare accordi espliciti e validati e lasciare invariata la selezione. Testare anche il caso di una legatura già esistente. |
| Moduli | `IExtensionsProvider::newSession` risolve lo script nella directory del manifest. `IExtensionSession` permette valutazione, chiamate e wrapping di un QObject con ownership C++. | Sperimentare un'unica estensione identificata e attendibile. Esporre solo il contratto del gesto alla sessione dedicata. Verificare esplicitamente l'abilitazione prima di aprire o riutilizzare la sessione. |
| Lifecycle | `ExtensionsProvider::reloadExtensions` invalida la cache QML e rilegge il registro. `enabledChanged` segnala i cambi di abilitazione. | Provare dapprima il caricamento dopo riavvio. Il reload a caldo richiede cancellazione del gesto e teardown della sessione e delle istanze UI. |
| Comandi e pannelli | `ICommandsRegister` supporta `reg/unreg`, il dispatcher gestisce gli handler e `ExtensionsProvider::perform` emette `dockRequested` per le form docked. | Verificare separatamente pulsante, stato del comando e handler. Usare il docking esistente se serve a una form. |

Il contratto del bridge dovrebbe preservare l'identità della vista e del
documento senza esporre oggetti dello score a JavaScript. Preview e stato
transitorio appartengono al gesto. Con strumento disattivo ogni evento
nuovo raggiunge il percorso nativo. Se lo strumento viene disattivato tra
press e release, cancel ripulisce il gesto e la pressione già consumata va
gestita fino alla fine della sequenza.

Le tre variabili principali di branding sono in `version.cmake`.
`src/app/main.cpp` usa il nome macchina per il nome applicazione Qt e
aggiunge un suffisso in sviluppo. Per il PoC il profilo esplicito consente
l'isolamento dei dati con il branding upstream. Identità del pacchetto,
pubblicazione e verifica delle condizioni Store spettano alla fase di rilascio.

## Aggiornamento upstream

Per una futura revisione, fissare nuovamente commit e gitlink, ripetere la
baseline, quindi riapplicare i commit infrastrutturali e funzionali. Per ogni
API ufficiale equivalente verificare coordinate, proprietà degli oggetti,
transazioni e cancellazione prima di sostituire l'adapter. Misurare file e
hunk esistenti modificati rispetto al commit base, codice aggiunto sotto
`reprise/` e variazioni dei gitlink. Le differenze semantiche, come l'ordine
degli eventi e la gestione degli oggetti trattenuti da Undo, vanno verificate
anche quando una revisione si applica senza conflitti.

## Bridge e Smart Slur

Il target statico `reprise_bridge` è opzionale e il valore predefinito di
`MUE_BUILD_REPRISE_BRIDGE` è `OFF`. Per abilitarlo nella directory di build
già configurata:

```powershell
cmake -S $source -B "$root/baseline" -DMUE_BUILD_REPRISE_BRIDGE=ON
cmake --build "$root/baseline" --parallel 4 --target MuseScoreStudio reprise_bridge_tests
```

La build `baseline` è stata riutilizzata per la compilazione incrementale.
La copia dei binari upstream originali è in `baseline-media`. Per riprodurre
il confronto usare `--gtest_filter=NotationViewInputControllerTests.*`
sul binario `notationscene_qml_tests.exe` e mantenere disponibile
la directory dei sorgenti alla stessa posizione usata in compilazione.

L'app factory registra il modulo nel lifecycle IoC di MuseScore. Il punto
di delega della vista riceve un hook per contesto e per vista. Il router
chiama il controller nativo per gli eventi rifiutati. Durante una sequenza
catturata conserva la responsabilità del rilascio anche dopo una
cancellazione. Il routing è limitato al mouse nella vista principale
modificabile, fuori dal note input.

Il modulo Smart Slur vive in `reprise/runtime/modules/smart-slur`. Il
manifest contribuisce un pulsante alla toolbar nativa Extensions.
`toolbar.js` arma e disarma lo strumento. `gesture.js` decide quando
iniziare, mostrare la preview e completare il gesto. La risoluzione degli
anchor, l'overlay Qt Quick e la transazione sono in C++.

Il bridge usa `hitElements`, che consulta gli elementi sotto il puntatore
senza aggiornare lo stato della selezione. Usa la trasformazione e la
tolleranza del controller nativo. Gli anchor sono interni al gesto.
Cambio documento, mutazione e Undo invalidano gli anchor. Prima del
commit il bridge controlla di nuovo che gli accordi occupino le posizioni
attese e chiama `EditSlur::addSlur` in una transazione di
`INotationUndoStack`. Il PoC supporta due accordi ordinari della stessa
voce e dello stesso sistema, in ordine temporale. L'overlay è una curva
geometrica semplificata, indipendente dalla notazione definitiva.

`MuseApi.RepriseTools` autorizza l'accesso al bridge soltanto al bundle
locale approvato tramite `REPRISE_DEV_BUNDLE_DIR`. Verifica la directory
canonica del chiamante e del manifest nativo, l'abilitazione dell'estensione
e il percorso canonico dello script. La configurazione di sviluppo è
esplicita e usa un profilo dedicato. Il PoC non definisce ancora una
procedura per distribuire bundle ufficiali o risolvere dipendenze fra più
moduli. I criteri di isolamento e packaging Store rimangono da validare
per la distribuzione.

### Avvio e collaudo

Con l'eseguibile aggiornato nella directory di installazione locale, dalla
stessa PowerShell usata per avviare l'app:

```powershell
$profile = "$root/smart-slur-profile"
$bundle = "$profile/AppData/extensions/reprise-smart-slur"
New-Item -ItemType Directory -Force $bundle | Out-Null
Copy-Item "$source/reprise/runtime/modules/smart-slur/*" $bundle
$env:REPRISE_DEV_BUNDLE_DIR = (Resolve-Path $bundle).Path
& "$root/install-baseline/bin/MuseScoreStudio5.exe" --user-data-dir $profile `
  "$source/src/engraving/tests/slur_data/addSlurs.mscx"
```

1. Abilitare **Reprise Smart Slur** dalla pagina Extensions e aprire la partitura.
2. Selezionare **Smart Slur** nella toolbar Extensions. Trascinare dal
   primo all'ultimo ottavo della prima battuta. Verificare la preview,
   il rilascio e un singolo passo Undo con `Ctrl+Z` seguito da Redo con
   `Ctrl+Shift+Z`.
3. Ripetere con `Esc`, cambio di focus, e rilascio sulla zona vuota.
   Provare più livelli di zoom e verificare che l'anchor segua la partitura.
4. Premere di nuovo il pulsante per disarmare lo strumento. Verificare
   selezione, trascinamento e comando di legatura nativo. Disabilitare
   l'estensione per verificare anche la rimozione del pulsante.
5. Cambiare `dragThreshold` in `gesture.js`, disarmare e riarmare lo
   strumento. La sessione della prossima pressione legge il file dal
   bundle locale. La modifica può essere provata anche riavviando l'app.

Extensions conserva la preferenza di abilitazione. L'armamento resta
transitorio. Senza `REPRISE_DEV_BUNDLE_DIR` e senza il flag diagnostico
`REPRISE_INPUT_DIAGNOSTIC` il modulo lascia disponibile il percorso
nativo. Il reload nativo disarma prima dell'uso di una nuova sessione.
La sessione JavaScript del gesto viene distrutta alla disattivazione.
La toolbar nativa richiede ancora un indicatore visivo dello stato armato.

### Evidenze di collaudo

La build incrementale dell'app e di `reprise_bridge_tests` è riuscita
sull'host. `smart-slur-tests.xml` registra 10 test superati, con zero
errori e zero test disattivati. I test verificano l'intera sequenza del
router, il passthrough, l'annullamento, la deregistrazione, le coordinate
convertite dall'adapter, l'invalidazione degli anchor, Undo/Redo sullo
score MuseScore 5 e il workflow JavaScript. Un controllo separato del
file esterno ha modificato la soglia in una nuova sessione JS e verificato
che il comportamento cambi senza build.

Windows Code Integrity ha bloccato l'avvio dell'eseguibile finale e del
binario upstream di input rilinkato sull'host, con evento 3077. La baseline
upstream e la prima integrazione del bridge hanno invece eseguito lo
smoke test offscreen. Nel guest VMware l'utente ha confermato
l'attivazione dal menu Extensions, il trascinamento con creazione della
legatura, Undo con `Ctrl+Z`, Redo con `Ctrl+Shift+Z`, annullamento con
`Esc` e ripristino del comportamento nativo dopo la disattivazione.
Il collaudo automatizzato via VMware VIX ha poi confermato i 10 test del
bridge, i 12 test attivi di input nativo e il pulsante nella toolbar
Extensions. Testflow ha individuato il controllo per nome nella sezione
di navigazione effettiva. Il log dell'app conferma sia l'armamento sia il
disarmo. Il ricaricamento nell'app dopo modifica del file esterno resta
da verificare separatamente. Il runner
`Run-Smart-Slur.cmd` è incluso in
`F:\Workspace\reprise-modular-poc\Reprise-Smart-Slur-f9d465a.iso`.
Usa una directory del profilo guest dedicata e mappa temporaneamente
`F:` per riprodurre i percorsi delle fixture incorporati dai test.

### Divergenza rispetto a MuseScore 5

| File | Modifica |
| --- | --- |
| `src/app/CMakeLists.txt` | Target statico opzionale, 7 righe aggiunte |
| `src/app/appfactory.cpp` | Registrazione IoC nella GUI, 7 righe aggiunte |
| `src/notationscene/qml/MuseScore/NotationScene/abstractnotationpaintview.cpp` | Creazione, delega e annullamento dell'hook, 31 righe aggiunte |
| `src/notationscene/qml/MuseScore/NotationScene/abstractnotationpaintview.h` | Membro dell'hook e notifica di perdita della cattura, 4 righe aggiunte |
| `src/notationscene/qml/MuseScore/NotationScene/inotationviewinputhook.h` | Nuovo contratto generico, 30 righe |

Il diff upstream totalizza 13 hunk. I quattro file preesistenti aggiungono
49 righe e il nuovo header ne aggiunge 30. I gitlink restano fissati ai
due SHA iniziali. L'unico punto di estensione nuovo nel core è la delega
di input. Routing, hit test, preview, transazione e adattamento Extensions
vivono nel codice Reprise, che conta 919 righe di bridge, 54 di runtime
e 303 di test esclusa la documentazione.

I rischi di aggiornamento sono il percorso degli eventi Qt Quick, la
semantica dei contesti IoC e il contratto di `IExtensionSession`, oltre
alla risoluzione degli anchor e alle transazioni di engraving. Il
workflow JavaScript dipende dal contratto di `GestureHost` e può essere
aggiornato separatamente. Il tracciamento di più bundle, le prove visuali
su monitor con DPI diversi e le legature su più sistemi restano aperti.
