# Reprise product version

Reprise uses the **1.3.x** series, starting at **1.3.0**. Reserve one patch number for each new candidate or distributable build. Rerunning configuration, incremental compilation, tests or a retry against the same candidate does not reserve anything. A failed candidate may leave a gap; do not reuse a reservation for different code. The eventual move to **2.0.0** is an explicit product decision for user-facing incompatibility, not a counter rollover and not an upstream engine upgrade.

Reprise's short version appears in About Reprise, the Reprise splash and the desktop CLI's -v / --version when the CLI is compiled in. It is not the MuseScore version. Native Qt application and MuseScore metadata, --long-version, plugin API version, score/schema versions and profile-directory names are unchanged. This change does not set Windows installer, PE or Microsoft Store/MSIX versions. Match the future product package metadata to the reserved version separately before submitting a release.

## Build pipeline (PowerShell example)

Use one durable ledger on the release workstation or a single release coordinator. Its parent directory must already exist and the ledger must be kept across checkout deletion, builds and restarts. Serialize across machines via that coordinator; independent ledgers do not provide uniqueness. Persist the reserved version in the candidate's build record and reuse it for that candidate.

    $ledger = '<absolute durable release directory>\reprise-version.txt'
    $version = (cmake "-DREPRISE_VERSION_LEDGER=$ledger" -P reprise/product/reserve-version.cmake)
    if ($LASTEXITCODE -ne 0) { throw 'Reprise version reservation failed' }
    cmake -S . -B '<existing build-directory choice>' "-DREPRISE_PRODUCT_VERSION=$version"
    # Continue with the usual configuration flags and cmake --build invocation.

If you configure a local test build without an override, the default is 1.3.0. Such an unreserved default is not a distributable candidate. Before building a different candidate, reconfigure with its new reserved version. The allocator rejects malformed or newer-series ledgers, does not overwrite the source checkout, and refuses patch numbers above 65535 for future MSIX compatibility.

## Candidate evidence

Keep three distinct values with each build: the reserved Reprise product version, the full Reprise source commit, and the full upstream MuseScore base pin declared for the branch. For this pilot, that upstream source pin is f9d465aa806cb800fea5d2540886e43576e16c59.

    git rev-parse HEAD
    git merge-base --is-ancestor f9d465aa806cb800fea5d2540886e43576e16c59 HEAD
    # From a desktop build that includes the CLI:
    RepriseNotation5.exe --version
    RepriseNotation5.exe --long-version

The ancestry check must exit successfully; update the documented base pin only when intentionally changing the upstream base. The native --long-version output reports the engine's version and the build revision as configured by that build. Do not infer the upstream base pin from that output: the reported revision may instead identify the Reprise checkout/build. Record both commits explicitly.
