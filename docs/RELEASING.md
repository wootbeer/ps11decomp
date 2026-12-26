# Releasing

A release is made by pushing a version tag. GitHub Actions then builds everything and publishes it on the Releases page,
with that version's part of `CHANGELOG.md` as its text:

- `ProjectS11-<version>-windows-x64.zip`
- `ProjectS11-<version>-linux-x64.tar.gz` (the Steam Deck too)
- `ProjectS11-<version>-android.apk`

Every other build makes the same files too (`ps11-downloads` on its page under Actions), but publishes nothing. The game itself is never included.

## Making a release
1. Put the new version in `VERSION`, write what changed in `CHANGELOG.md` under the same number, and commit both on `main`.
   Android takes only a higher version as an update.
2. Tag that commit `v` and the version, and push the tag:
```
git checkout main
git pull
git tag v0.1.0
git push origin v0.1.0
```
It stops, and publishes nothing, if the tag isn't the version in `VERSION`, if `CHANGELOG.md` says nothing about it, or if
the signing key is missing.

## The Android signing key
Android installs an update only if it is signed with the same key as the app that is there. There is one key, kept in
the repository's secrets, for releases and for the builds under Actions, so each installs over the one before. Builds of
forks and on your own machine are signed with a debug key, which differs from machine to machine.

Make the key once, with Java's `keytool` (it comes with any JDK, and with Android Studio in
`C:\Program Files\Android\Android Studio\jbr\bin`). It asks for a password: use a long one.
```
keytool -genkeypair -v -keystore ps11-release.jks -alias ps11 -keyalg RSA -keysize 4096 -validity 10000 -dname "CN=wootbeer"
```
Keep a copy of the file and its password somewhere safe, and never in the repository. If they are lost, nobody can update:
they would have to uninstall the app, and lose their saved games.

On GitHub: Settings, Secrets and variables, Actions, New repository secret, four times:

| Secret | Value |
|---|---|
| `PS11_KEYSTORE_BASE64` | the file in base64 (below) |
| `PS11_KEYSTORE_PASSWORD` | the password |
| `PS11_KEY_ALIAS` | `ps11` |
| `PS11_KEY_PASSWORD` | the password again |

The file in base64, to the clipboard, in PowerShell:
```
[Convert]::ToBase64String([IO.File]::ReadAllBytes("$PWD\ps11-release.jks")) | Set-Clipboard
```
On Linux: `base64 -w0 ps11-release.jks`.

To sign a build on your own machine, set `PS11_KEYSTORE` to the file's path and the last three of the table, then
`./gradlew assembleRelease`.
