package io.github.wootbeer.ps11;

import android.app.Activity;
import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.content.ClipData;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.util.DisplayMetrics;
import android.widget.Toast;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.io.Writer;
import java.text.SimpleDateFormat;
import java.util.ArrayDeque;
import java.util.Arrays;
import java.util.Date;
import java.util.Locale;

/** The launcher shortcut "Share a log": puts what the game wrote (port/log.c) and what Android knows of its last ends
 *  in one text, and offers it to other apps. Nothing is sent before the player chooses one. It has a process and a task
 *  of its own, so it works while the game hangs, and doesn't end a game that waits in the background. */
public class LogActivity extends Activity {
    private static final int MOST_LINES = 400;

    /** In the app's cache, where LogProvider reads it. */
    static File shared(Context c) { return new File(c.getCacheDir(), "ProjectS11-log.txt"); }

    private static File setupLog(Context c) { return new File(c.getFilesDir(), "log-setup.txt"); }

    @Override
    protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        share(this);
        finish();
    }

    static void share(Activity a) {
        try {
            Writer out = new OutputStreamWriter(new FileOutputStream(shared(a)), "UTF-8");
            try {
                write(a, out);
            } finally {
                out.close();
            }
        } catch (IOException e) {
            Toast.makeText(a, "Couldn't write the log: " + e.getMessage(), Toast.LENGTH_LONG).show();
            return;
        }
        Uri uri = Uri.parse("content://" + a.getPackageName() + ".log/" + shared(a).getName());
        Intent send = new Intent(Intent.ACTION_SEND);
        send.setType("text/plain");
        send.putExtra(Intent.EXTRA_SUBJECT, "Project S-11 log");
        send.putExtra(Intent.EXTRA_STREAM, uri);
        send.setClipData(ClipData.newRawUri(null, uri));    /* lets the chosen app read it */
        send.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        try {
            a.startActivity(Intent.createChooser(send, "Share the log"));
        } catch (RuntimeException e) {
            Toast.makeText(a, "No app here can take the log.", Toast.LENGTH_LONG).show();
        }
    }

    /** What happened while the ROM was looked for. */
    static void noteSetup(Context c, String text) {
        File f = setupLog(c);
        try {
            Writer out = new OutputStreamWriter(new FileOutputStream(f, f.length() < 10000), "UTF-8");
            try {
                out.write(time(System.currentTimeMillis()) + "  " + text + "\n");
            } finally {
                out.close();
            }
        } catch (IOException ignored) {
        }
    }

    private static String time(long at) {
        return new SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.ROOT).format(new Date(at));
    }

    private static void write(Context c, Writer out) throws IOException {
        DisplayMetrics screen = c.getResources().getDisplayMetrics();
        String version = "?";
        try {
            version = c.getPackageManager().getPackageInfo(c.getPackageName(), 0).versionName;
        } catch (Exception ignored) {
        }
        out.write("Project S-11 " + version + ", " + time(System.currentTimeMillis()) + "\n");
        out.write(Build.MANUFACTURER + " " + Build.MODEL + ", Android " + Build.VERSION.RELEASE + " (" + Build.VERSION.SDK_INT
            + "), " + Arrays.toString(Build.SUPPORTED_ABIS) + "\n");
        out.write("Screen " + screen.widthPixels + " x " + screen.heightPixels + ", density " + screen.density + "\n");
        long rom = new File(c.getFilesDir(), "gamefiles/ps11.gbc").length();
        out.write(rom == Importer.ROM_SIZE ? "The ROM is there\n" : "No ROM (" + rom + " bytes)\n");

        file(out, "Looking for the ROM", setupLog(c));
        file(out, "The game, last start", new File(c.getFilesDir(), "log.txt"));
        file(out, "The game, the start before", new File(c.getFilesDir(), "log-before.txt"));
        if (Build.VERSION.SDK_INT >= 30)
            ends(c, out);

        /* an app gets only its own part of the system's log; crashes are in it */
        title(out, "The system's log of this app");
        Process p = null;
        try {
            p = new ProcessBuilder("logcat", "-d", "-v", "time", "-t", "" + MOST_LINES).redirectErrorStream(true).start();
            lines(out, p.getInputStream());
        } catch (IOException e) {
            out.write(e + "\n");
        } finally {
            if (p != null)
                p.destroy();
        }
    }

    private static void title(Writer out, String text) throws IOException { out.write("\n==== " + text + " ====\n"); }

    private static void file(Writer out, String name, File f) throws IOException {
        title(out, name);
        if (!f.exists()) {
            out.write("nothing\n");
            return;
        }
        try {
            lines(out, new FileInputStream(f));
        } catch (IOException e) {
            out.write(e + "\n");
        }
    }

    /** The last lines, all of a short text. */
    private static void lines(Writer out, InputStream in) throws IOException {
        ArrayDeque<String> last = new ArrayDeque<>();
        BufferedReader r = new BufferedReader(new InputStreamReader(in, "UTF-8"));
        try {
            String line;
            while ((line = r.readLine()) != null) {
                last.add(line);
                if (last.size() > MOST_LINES)
                    last.remove();
            }
        } finally {
            r.close();
        }
        for (String line : last)
            out.write(line + "\n");
    }

    /** Why Android says the app's processes ended: a crash, too little memory, the player... */
    @android.annotation.TargetApi(30)
    private static void ends(Context c, Writer out) throws IOException {
        title(out, "How it ended before");
        ActivityManager m = (ActivityManager) c.getSystemService(Context.ACTIVITY_SERVICE);
        boolean traced = false;
        try {
            for (ApplicationExitInfo e : m.getHistoricalProcessExitReasons(c.getPackageName(), 0, 10)) {
                String description = e.getDescription();
                out.write(time(e.getTimestamp()) + "  " + reason(e.getReason()) + ", status " + e.getStatus() + ", "
                    + e.getPss() / 1024 + " MB" + (description != null ? ", " + description : "") + "\n");
                if (e.getReason() != ApplicationExitInfo.REASON_ANR || traced)
                    continue;
                InputStream trace = e.getTraceInputStream();
                if (trace != null) {
                    lines(out, trace);
                    traced = true;
                }
            }
        } catch (RuntimeException e) {
            out.write(e + "\n");
        }
    }

    @android.annotation.TargetApi(30)
    private static String reason(int reason) {
        switch (reason) {
        case ApplicationExitInfo.REASON_EXIT_SELF: return "ended by itself";
        case ApplicationExitInfo.REASON_SIGNALED: return "ended by a signal";
        case ApplicationExitInfo.REASON_LOW_MEMORY: return "ended for lack of memory";
        case ApplicationExitInfo.REASON_CRASH: return "crash in Java";
        case ApplicationExitInfo.REASON_CRASH_NATIVE: return "crash in the game";
        case ApplicationExitInfo.REASON_ANR: return "didn't answer";
        case ApplicationExitInfo.REASON_USER_REQUESTED: return "ended by the player";
        default: return "ended, reason " + reason;
        }
    }
}
