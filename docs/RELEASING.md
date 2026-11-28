# Releasing

Pushing a tag such as `v1.0.0` runs `.github/workflows/release.yml`. It builds the Android
bundles and, once the Apple secrets exist, uploads the iOS + watchOS build to App Store Connect.
The tag sets the version name; the workflow run number is used as the build number, so it
always increases.

```bash
git tag v1.0.0 && git push origin v1.0.0
```

A manual run from the Actions tab ("Run workflow") is a dry run: it builds the Android bundles
as downloadable artifacts and creates no GitHub release.

## What has and has not been exercised

| Part | State |
| :--- | :--- |
| Android release bundles, unsigned | The same Gradle `bundleRelease` tasks run in CI on every push |
| The release workflow itself | Written, **not yet run**: start with a manual dry run |
| Android signing | Configured, **not exercised**: needs your keystore secrets |
| Apple archive and upload | Written, **not exercised**: needs your Apple Developer account and secrets |

Expect to adjust the Apple job the first time it runs; signing problems only show up with real
credentials.

## One-time setup: Android

1. Create an upload keystore on your own machine. Keep the file and passwords somewhere safe;
   never commit them.

   ```bash
   keytool -genkeypair -v -keystore upload.jks -alias panchangkit -keyalg RSA -keysize 2048 -validity 10000
   ```

2. Encode it for GitHub:

   ```bash
   base64 -i upload.jks | pbcopy
   ```

   (On Linux: `base64 -w0 upload.jks`.)

3. In the repository on GitHub, go to **Settings → Secrets and variables → Actions** and add:

   | Secret | Value |
   | :--- | :--- |
   | `ANDROID_KEYSTORE_BASE64` | the base64 text from step 2 |
   | `ANDROID_KEYSTORE_PASSWORD` | the keystore password |
   | `ANDROID_KEY_ALIAS` | `panchangkit` (or the alias you chose) |
   | `ANDROID_KEY_PASSWORD` | the key password |

4. In Play Console, enrol each app in Play App Signing when you create it. The keystore above
   is then only the *upload* key, which Google can reset if it is ever lost.

After a tagged run, download the three `.aab` files from the GitHub release and upload them in
Play Console:

| File | Play Console app | Track |
| :--- | :--- | :--- |
| `panchangkit-phone-x.y.z.aab` | PanchangKit | phone |
| `panchangkit-wear-x.y.z.aab` | PanchangKit | Wear OS form factor |
| `panchang-watchface-x.y.z.aab` | Panchang watch face | Wear OS |

The phone and watch bundles share an application id, so they get different version codes
automatically (build number × 10, and × 10 + 1).

To sign a release build locally instead, set the same four values as environment variables
`PANCHANG_KEYSTORE_FILE` (a path), `PANCHANG_KEYSTORE_PASSWORD`, `PANCHANG_KEY_ALIAS` and
`PANCHANG_KEY_PASSWORD` before running Gradle.

## One-time setup: Apple

1. Enrol in the Apple Developer Program and note your **Team ID** (Membership page).
2. In App Store Connect, create the app with bundle id `com.nareshagarwal.panchangkit`.
3. In the developer portal, register the App Group `group.com.nareshagarwal.panchangkit`.
4. In App Store Connect, go to **Users and Access → Integrations → App Store Connect API** and
   create a key with the **App Manager** role (use **Admin** if automatic signing fails to
   create profiles). Download the `.p8` file; it can only be downloaded once.
5. Add these repository secrets:

   | Secret | Value |
   | :--- | :--- |
   | `APPLE_TEAM_ID` | your 10-character team id |
   | `APP_STORE_CONNECT_KEY_ID` | the key id shown next to the key |
   | `APP_STORE_CONNECT_ISSUER_ID` | the issuer id shown above the key list |
   | `APP_STORE_CONNECT_KEY_P8` | the full text of the `.p8` file |

After a tagged run the build appears under **TestFlight** in App Store Connect within a few
minutes. From there, test it, attach it to a version and submit it for review.

## Before the first public release

- Replace nothing in the code: versions come from the tag.
- Have screenshots, the listing text (`docs/store/LISTING.md`) and the privacy policy URL
  (`docs/PRIVACY.md`) ready in both consoles.
- Run the apps on real watches at least once.
