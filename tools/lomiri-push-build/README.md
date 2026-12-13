# lomiri-push-service build (felix)

Builds lomiri-push-service for arm64 (branch `ubports/24.04-2.x`) with one change:
the client connection to the push server is dialled with TCP keepalive **off**.

Why: Go's `net.DialTimeout` turns on TCP keepalive every 15 s. With the screen
off, each probe and its ACK wake the phone (Wi-Fi OOB IRQ) every ~13 s. The push
protocol has its own application-level ping, so TCP keepalive is not needed.

```
./build-lomiri-push.sh ~/dev/ubports-refs/lomiri-push-service
```

The `.deb` files are written next to the source folder.
