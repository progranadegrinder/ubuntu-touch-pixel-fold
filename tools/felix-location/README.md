# felix-location

`felix.FelixLocation`, a small helper run inside Waydroid with `app_process`, gives
Android a full gps location (latitude, longitude, accuracy, altitude, speed,
bearing). `cmd location providers set-test-provider-location` only takes latitude,
longitude and accuracy, so Waze showed no speed and gave no speed warnings.

`felix-waydroid-gps` (google-felix) copies `felix-location.dex` from
`/usr/share/felix/` into Waydroid's `/data/local/tmp/` and feeds it one line per
position: `L <lat> <lon> <accuracy> <altitude|nan> <speed m/s|nan> <bearing|nan>`.
It runs the helper as root first (caller package `root`), then as the shell user
through `su 2000` (`com.android.shell`); if both fail it falls back to `cmd`.

## Build

```
sdkmanager --sdk_root=$HOME/Android/Sdk "platforms;android-35" "build-tools;35.0.0"
./build.sh
```

Output: `out/felix-location.dex` → google-felix `overlay/system/usr/share/felix/felix-location.dex`.

## Test by hand (on the Fold)

```
sudo cp out/felix-location.dex ~phablet/.local/share/waydroid/data/local/tmp/
echo "L 38.7 -9.1 5 100 13.9 90" | sudo waydroid shell -- sh -c \
  'CLASSPATH=/data/local/tmp/felix-location.dex app_process /system/bin felix.FelixLocation root'
```

`OK` = the location was set; `ERR ...` = the reason it was refused.
