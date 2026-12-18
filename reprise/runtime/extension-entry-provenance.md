# Native extension entry provenance

The review bundle currently has one manifest and keeps the existing plugin code in isolated module directories. It is not installable until native permissions, persisted settings and the public menu are verified. No change to the `muse` pin is needed to review this host patch.

`extension-entry-provenance.patch` is a proposed generic framework change for the pinned `ec2eb0d5cb70a889fbd530856f4bfc3cca1b7aef`. Verify with `git -C muse apply --check ../reprise/runtime/extension-entry-provenance.patch`; normal builds do not apply it. It adds a trailing optional field to the internal API context and populates it only from a canonical entry inside the same bundle. This is native metadata, not a new exposed file-loading API. Other users of the context continue to receive an empty field by default.

After reviewing and testing on an isolated framework checkout, the app bridge must use it together with the existing enabled-winner and installed-root checks. A nested macro's basename editor or gesture is resolved only in its module, through `containedAssetForInstalledEntry`. The app installation owns the fixed namespace-to-settings-key map. The registered product extension owns all workflows and preference UI; scope IDs remain the old persisted keys, not separate installed extensions. Neither a script argument, declaration from an untrusted extension or namespace prefix can grant approval.

The next end-to-end gates are gesture session and toolbar visibility mapping, sharing the unified preferences editor with the correct independently scoped storage, coexistence refusal with the separate pilot packages, and Windows GUI verification. The final package alone will receive the approved card artwork.
