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


### Optional installed pilot

For a disposable desktop candidate, configure both
`MUE_BUILD_REPRISE_BRIDGE=ON` and `MUE_INSTALL_REPRISE_SMART_SLUR_PILOT=ON`.
Install the application normally. This stages three API2 plugin files in
the app resources' `extensions/smart-slur` directory. The ordinary
Extensions registry discovers the bundle, but the pilot never enables it.
Enable it explicitly in Extensions, then select Smart Slur from the toolbar.
Use Extensions to disable it and verify native input resumes.

Trust only a protected installation root for a distributed pilot. The host
compares canonical locations, excludes a renamed or redirected bundle, and
still requires an enabled manifest and an in-bundle non-escaping script.
The explicit developer environment override remains for isolated local
fixtures; neither build option enables arbitrary user extensions. With the
installed-pilot flag off, no bundle is installed and no installed path is
trusted. With the bridge flag off, the capability is not registered at all.