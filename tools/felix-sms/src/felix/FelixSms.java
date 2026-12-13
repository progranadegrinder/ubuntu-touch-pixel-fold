// Felix: deliver an SMS received by Ubuntu Touch (ofono) to Waydroid's Android,
// so apps that only read verification codes automatically (SMS Retriever / SMS
// User Consent in Google Play services, apps with RECEIVE_SMS) can see it.
// Waydroid has no modem, so no SMS ever reaches Android on its own.
//
// Run inside Waydroid as root with app_process, one message per line on stdin:
//   CLASSPATH=/data/local/tmp/felix-sms.dex app_process /system/bin felix.FelixSms [smsapp]
//   S <sender, base64 UTF-8> <body, base64 UTF-8>
// [smsapp]: package of the default SMS app; it also gets SMS_DELIVER (optional).
// The message is turned into GSM 03.40 SMS-DELIVER PDUs (UCS-2, concatenated
// when longer than 70 characters) and broadcast as SMS_RECEIVED, like the
// telephony stack does. Only root (or system) may send that protected broadcast.
// Prints "OK <parts>" per message, "ERR <reason>" on failure. Never prints the text.
package felix;

import android.content.Intent;
import android.os.IBinder;

import java.io.BufferedReader;
import java.io.ByteArrayOutputStream;
import java.io.InputStreamReader;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Base64;
import java.util.Calendar;
import java.util.List;
import java.util.TimeZone;

public final class FelixSms {
    private static final String SMS_RECEIVED = "android.provider.Telephony.SMS_RECEIVED";
    private static final String SMS_DELIVER = "android.provider.Telephony.SMS_DELIVER";
    private static final String RECEIVE_SMS = "android.permission.RECEIVE_SMS";
    private static final int OP_RECEIVE_SMS = 16;            // AppOpsManager.OP_RECEIVE_SMS
    private static final int FLAG_RECEIVER_FOREGROUND = 0x10000000;
    private static final int FLAG_RECEIVER_INCLUDE_BACKGROUND = 0x01000000;
    private static final int USER_SYSTEM = 0;

    private static Object activityManager;
    private static Method broadcast;
    private static int reference = (int) (System.currentTimeMillis() & 0xff);

    private static void connect() throws Exception {
        Class<?> sm = Class.forName("android.os.ServiceManager");
        IBinder b = (IBinder) sm.getMethod("getService", String.class).invoke(null, "activity");
        if (b == null)
            throw new IllegalStateException("no activity service");
        activityManager = Class.forName("android.app.IActivityManager$Stub")
                .getMethod("asInterface", IBinder.class).invoke(null, b);
        for (Method m : activityManager.getClass().getMethods()) {
            if (!m.getName().equals("broadcastIntentWithFeature"))
                continue;
            Class<?>[] t = m.getParameterTypes();
            // A13..A16: (caller, featureId, intent, resolvedType, resultTo, resultCode,
            // resultData, map, requiredPermissions, excludePermissions, excludePackages,
            // appOp, options, serialized, sticky, userId)
            if (t.length == 16 && t[2] == Intent.class && t[5] == int.class
                    && t[8] == String[].class && t[11] == int.class && t[15] == int.class) {
                broadcast = m;
                return;
            }
            throw new IllegalStateException("unexpected broadcastIntentWithFeature" + Arrays.toString(t));
        }
        throw new IllegalStateException("IActivityManager.broadcastIntentWithFeature not found");
    }

    private static void send(Intent intent) throws Exception {
        Object[] a = new Object[16];
        a[2] = intent;
        a[5] = -1;                                  // Activity.RESULT_OK
        a[8] = new String[] {RECEIVE_SMS};
        a[11] = OP_RECEIVE_SMS;
        a[13] = false;
        a[14] = false;
        a[15] = USER_SYSTEM;
        broadcast.invoke(activityManager, a);
    }

    // ---- GSM 03.40 SMS-DELIVER ----

    private static int bcd(int v) {
        return ((v % 10) << 4) | (v / 10 % 10);     // swapped semi-octets
    }

    private static byte[] packGsm7(String s) {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        int acc = 0, bits = 0;
        for (int i = 0; i < s.length(); i++) {
            acc |= (s.charAt(i) & 0x7f) << bits;
            bits += 7;
            while (bits >= 8) {
                out.write(acc & 0xff);
                acc >>>= 8;
                bits -= 8;
            }
        }
        if (bits > 0)
            out.write(acc & 0xff);
        return out.toByteArray();
    }

    // TP-OA: a phone number, or an alphanumeric sender such as "MB WAY".
    private static void address(ByteArrayOutputStream out, String a) {
        String s = a.trim();
        if (s.matches("\\+?[0-9]{1,20}")) {
            boolean intl = s.startsWith("+");
            String d = intl ? s.substring(1) : s;
            out.write(d.length());
            out.write(intl ? 0x91 : 0x81);
            for (int i = 0; i < d.length(); i += 2) {
                int lo = d.charAt(i) - '0';
                int hi = i + 1 < d.length() ? d.charAt(i + 1) - '0' : 0xf;
                out.write((hi << 4) | lo);
            }
            return;
        }
        // Alphanumeric: GSM 7-bit, at most 11 characters. Letters, digits and this
        // punctuation have the same codes in ASCII and the GSM default alphabet.
        StringBuilder g = new StringBuilder();
        for (int i = 0; i < s.length() && g.length() < 11; i++) {
            char c = s.charAt(i);
            g.append((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')
                    || " .,-+()!?:/".indexOf(c) >= 0 ? c : ' ');
        }
        if (g.length() == 0)
            g.append('?');
        byte[] p = packGsm7(g.toString());
        out.write((g.length() * 7 + 3) / 4);        // useful semi-octets
        out.write(0xd0);
        out.write(p, 0, p.length);
    }

    private static List<byte[]> pdus(String sender, String body) {
        List<String> parts = new ArrayList<>();
        if (body.length() <= 70) {
            parts.add(body);
        } else {
            int i = 0;
            while (i < body.length()) {
                int end = Math.min(i + 67, body.length());
                if (end < body.length() && Character.isHighSurrogate(body.charAt(end - 1)))
                    end--;
                parts.add(body.substring(i, end));
                i = end;
            }
        }
        reference = (reference + 1) & 0xff;
        Calendar now = Calendar.getInstance(TimeZone.getTimeZone("UTC"));
        List<byte[]> res = new ArrayList<>();
        for (int n = 0; n < parts.size(); n++) {
            boolean udh = parts.size() > 1;
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            out.write(0x00);                         // no SMSC address
            out.write(0x04 | (udh ? 0x40 : 0));      // SMS-DELIVER, no more messages, UDHI
            address(out, sender);
            out.write(0x00);                         // TP-PID
            out.write(0x08);                         // TP-DCS: UCS-2
            out.write(bcd(now.get(Calendar.YEAR) % 100));
            out.write(bcd(now.get(Calendar.MONTH) + 1));
            out.write(bcd(now.get(Calendar.DAY_OF_MONTH)));
            out.write(bcd(now.get(Calendar.HOUR_OF_DAY)));
            out.write(bcd(now.get(Calendar.MINUTE)));
            out.write(bcd(now.get(Calendar.SECOND)));
            out.write(0x00);                         // UTC
            byte[] text = parts.get(n).getBytes(StandardCharsets.UTF_16BE);
            if (udh) {
                out.write(6 + text.length);
                out.write(new byte[] {5, 0, 3, (byte) reference, (byte) parts.size(), (byte) (n + 1)}, 0, 6);
            } else {
                out.write(text.length);
            }
            out.write(text, 0, text.length);
            res.add(out.toByteArray());
        }
        return res;
    }

    private static Intent intent(String action, byte[][] pdus) {
        Intent i = new Intent(action);
        i.putExtra("pdus", pdus);
        i.putExtra("format", "3gpp");
        i.addFlags(FLAG_RECEIVER_FOREGROUND | FLAG_RECEIVER_INCLUDE_BACKGROUND);
        return i;
    }

    private static String b64(String s) {
        return new String(Base64.getDecoder().decode(s), StandardCharsets.UTF_8);
    }

    public static void main(String[] args) throws Exception {
        String smsApp = args.length > 0 && !args[0].isEmpty() && !args[0].equals("null") ? args[0] : null;
        try {
            connect();
        } catch (Throwable t) {
            System.out.println("ERR " + t);
            System.out.flush();
            System.exit(1);
        }
        BufferedReader in = new BufferedReader(new InputStreamReader(System.in));
        String line;
        while ((line = in.readLine()) != null) {
            String[] f = line.trim().split("\\s+");
            if (f.length < 3 || !f[0].equals("S"))
                continue;
            try {
                byte[][] p = pdus(b64(f[1]), b64(f[2])).toArray(new byte[0][]);
                if (smsApp != null) {
                    Intent d = intent(SMS_DELIVER, p);
                    d.setPackage(smsApp);
                    send(d);
                }
                send(intent(SMS_RECEIVED, p));
                System.out.println("OK " + p.length);
            } catch (InvocationTargetException e) {
                System.out.println("ERR " + e.getCause());
            } catch (Exception e) {
                System.out.println("ERR " + e);
            }
            System.out.flush();
        }
    }
}
