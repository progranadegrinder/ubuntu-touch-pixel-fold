# felix-sms

Waydroid has no modem, so an SMS only ever reaches Ubuntu Touch. Android apps
that wait for a verification code and only read it automatically (MB WAY, and
other apps using Google Play services' SMS Retriever or SMS User Consent) never
see it.

- `felix.FelixSms` (`felix-sms.dex`), run inside Waydroid as root with
  `app_process`, turns a message into GSM 03.40 SMS-DELIVER PDUs (UCS-2,
  concatenated above 70 characters) and broadcasts `SMS_RECEIVED` (and
  `SMS_DELIVER` to the default SMS app, if there is one), as the telephony stack
  does. Input, one line per message: `S <sender base64> <text base64>`.
  Output: `OK <parts>` or `ERR <reason>`.
- `felix-waydroid-sms` (google-felix, `/usr/libexec/felix/`, systemd unit
  `felix-waydroid-sms.service`) listens for ofono's `IncomingMessage` on the
  system bus and, while Waydroid is running, passes the message to the helper.
  Sender and text are never logged.

Which messages are forwarded: first word of `~phablet/.config/felix/waydroid-sms`:
`codes` (default, only messages with a 4-8 digit code), `all`, or `off`.
Forwarded messages can be read by any Android app holding `RECEIVE_SMS`.

## Build

```
./build.sh
```

Output: `out/felix-sms.dex` → google-felix `overlay/system/usr/share/felix/felix-sms.dex`.

## Test by hand (on the Fold)

```
sudo install -m 644 felix-sms.dex /usr/share/felix/   # or copy to Waydroid's /data/local/tmp
sudo /usr/libexec/felix/felix-waydroid-sms --test "MB WAY" "Codigo de teste 123456"
sudo /usr/libexec/felix/felix-waydroid-sms --last     # the newest SMS received in UT
sudo waydroid shell -- logcat -d | grep -iE "sms|SmsRetriever|Consent" | tail -30
```
