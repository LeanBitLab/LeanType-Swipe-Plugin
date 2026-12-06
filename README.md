# LeanType Swipe Plugin

Swipe typing for [LeanType](https://github.com/LeanBitLab/LeanType), as a separate APK so the keyboard itself does not
grow. The plugin holds the native engine (arm64) and its 2 MB model. LeanType loads it at runtime.

## Install

Requires LeanType 4.4.2 or newer (arm64 phones). Older versions cannot load the plugin.

Download `swipe_plugin-arm64-v8a.apk` from the latest release, then in LeanType open Settings > Gesture typing >
Open-source swipe typing and load it (or tap Download there). The keyboard only accepts a plugin signed with this
project's release key.

## Languages

English, French, German and Spanish use the neural model. Every other language with a dictionary is matched by the
shape of the swipe alone, with no training data. Accuracy depends on the dictionary (coverage, real word frequencies).

## Build

```
plugin/fetch-model.sh                 # downloads the model and checks its hash
cd plugin && ./gradlew :app:assembleRelease
```

Signing reads `plugin/keystore.properties` (see `keystore.properties.example`); without it the APK is debug-signed and
the release keyboard rejects it. A `plugin-v*` tag builds, signs and releases it (`.github/workflows/plugin-release.yml`).

## Harness

`harness/` holds the scripts used to measure the engine (accuracy per language, speed on a phone). They need the
upstream OpenSwipe checkout in `upstream/` and swipe data in `bench-data/`, neither is stored here. The swipe data
used for testing is HeliBoard's gesture data (CC BY-SA); it is only used for testing, never for training, and no
derived files are included.

## Credits and licence

MIT, see `LICENSE`. The engine is [OpenSwipe](https://github.com/itsdestin/openswipe) by Destin Moss (MIT), modified
here; the model was trained on FUTO's swipe data (MIT). Details in `plugin/app/src/main/cpp/engine/README.md`.

## Support the development

If you find this project helpful, consider supporting the continuous development of the LeanType ecosystem:

<div align="left">
  <a href="https://github.com/sponsors/LeanBitLab" target="_blank">
    <img src="https://img.shields.io/badge/Sponsor-GitHub%20Sponsors-EA4AAA?style=for-the-badge&logo=githubsponsors&logoColor=white" alt="GitHub Sponsors" />
  </a>
  <a href="https://opencollective.com/leanbitlab-org" target="_blank">
    <img src="https://img.shields.io/badge/Donate-Open%20Collective-7B93FE?style=for-the-badge&logo=opencollective&logoColor=white" alt="Open Collective" />
  </a>
</div>
