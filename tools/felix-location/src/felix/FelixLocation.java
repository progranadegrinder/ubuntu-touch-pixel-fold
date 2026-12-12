// Felix: give Waydroid's Android a full gps location (with speed, bearing and
// altitude), which `cmd location providers set-test-provider-location` cannot
// do (it only takes latitude, longitude, accuracy and time).
//
// Run inside Waydroid with app_process, reading one location per line on stdin:
//   CLASSPATH=/data/local/tmp/felix-location.dex app_process /system/bin felix.FelixLocation <package>
//   L <lat> <lon> <accuracy m> <altitude m|nan> <speed m/s|nan> <bearing deg|nan>
// <package> is the caller's package for the location service: "root" when run
// as root, "com.android.shell" when run as the shell user. The gps test provider
// must already exist (felix-waydroid-gps adds it with `cmd location`).
// Prints "OK" after the first location set, "ERR <reason>" and exits on failure.
package felix;

import android.location.Location;
import android.os.IBinder;
import android.os.SystemClock;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;

public final class FelixLocation {
    private static Object locationManager;
    private static Method setTestProviderLocation;

    private static void connect() throws Exception {
        Class<?> serviceManager = Class.forName("android.os.ServiceManager");
        IBinder binder = (IBinder) serviceManager.getMethod("getService", String.class)
                .invoke(null, "location");
        if (binder == null)
            throw new IllegalStateException("no location service");
        Class<?> stub = Class.forName("android.location.ILocationManager$Stub");
        locationManager = stub.getMethod("asInterface", IBinder.class).invoke(null, binder);
        for (Method m : locationManager.getClass().getMethods()) {
            if (m.getName().equals("setTestProviderLocation") && m.getParameterTypes().length == 4) {
                setTestProviderLocation = m;
                return;
            }
        }
        throw new IllegalStateException("ILocationManager.setTestProviderLocation(4) not found");
    }

    private static double num(String s) {
        try {
            return Double.parseDouble(s);
        } catch (NumberFormatException e) {
            return Double.NaN;
        }
    }

    public static void main(String[] args) throws Exception {
        final String pkg = args.length > 0 ? args[0] : "root";
        try {
            connect();
        } catch (Throwable t) {
            System.out.println("ERR " + t);
            System.out.flush();
            System.exit(1);
        }
        BufferedReader in = new BufferedReader(new InputStreamReader(System.in));
        boolean first = true;
        String line;
        while ((line = in.readLine()) != null) {
            String[] f = line.trim().split("\\s+");
            if (f.length < 4 || !f[0].equals("L"))
                continue;
            double lat = num(f[1]), lon = num(f[2]), acc = num(f[3]);
            if (Double.isNaN(lat) || Double.isNaN(lon))
                continue;
            double alt = f.length > 4 ? num(f[4]) : Double.NaN;
            double speed = f.length > 5 ? num(f[5]) : Double.NaN;
            double bearing = f.length > 6 ? num(f[6]) : Double.NaN;

            Location loc = new Location("gps");
            loc.setLatitude(lat);
            loc.setLongitude(lon);
            loc.setAccuracy(Double.isNaN(acc) || acc <= 0 ? 20f : (float) acc);
            if (!Double.isNaN(alt))
                loc.setAltitude(alt);
            if (!Double.isNaN(speed) && speed >= 0) {
                loc.setSpeed((float) speed);
                loc.setSpeedAccuracyMetersPerSecond(1.0f);
            }
            if (!Double.isNaN(bearing) && bearing >= 0) {
                loc.setBearing((float) bearing);
                loc.setBearingAccuracyDegrees(10.0f);
            }
            loc.setTime(System.currentTimeMillis());
            loc.setElapsedRealtimeNanos(SystemClock.elapsedRealtimeNanos());
            try {
                setTestProviderLocation.invoke(locationManager, "gps", loc, pkg, null);
            } catch (InvocationTargetException e) {
                System.out.println("ERR " + e.getCause());
                System.out.flush();
                System.exit(1);
            }
            if (first) {
                System.out.println("OK");
                System.out.flush();
                first = false;
            }
        }
    }
}
