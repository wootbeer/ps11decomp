package io.github.wootbeer.ps11;

import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.content.pm.ResolveInfo;
import android.database.Cursor;
import android.net.Uri;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import android.util.Log;

import java.io.BufferedInputStream;
import java.io.Closeable;
import java.io.File;
import java.io.FileOutputStream;
import java.io.FilterInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/** Finds the player's ROM in a picked folder, picked or shared files, or a typed path, including inside
 *  zips and whatever its name, and copies it into the app. Based on Descent-GX's Descore importer.
 *  Runs on a background thread. */
final class Importer {
    private Importer() {}

    /** A file or folder: a document in a picked tree, a single picked document, or a plain File. */
    static final class Source {
        final String name;
        final boolean isDir;
        final long size;
        final Uri treeUri;
        final String docId;
        final Uri docUri;
        final File file;

        private Source(String name, boolean isDir, long size, Uri treeUri, String docId, Uri docUri, File file) {
            this.name = name;
            this.isDir = isDir;
            this.size = size;
            this.treeUri = treeUri;
            this.docId = docId;
            this.docUri = docUri;
            this.file = file;
        }

        static Source fromTree(Uri tree) {
            return new Source("", true, -1, tree, DocumentsContract.getTreeDocumentId(tree), null, null);
        }

        static Source fromFile(File f) {
            return new Source(f.getName(), f.isDirectory(), f.isDirectory() ? -1 : f.length(), null, null, null, f);
        }

        /** A document from ACTION_OPEN_DOCUMENT or a share. */
        static Source fromDocument(Context c, Uri u) {
            String name = "";
            long size = -1;
            try {
                Cursor cur = c.getContentResolver().query(u,
                    new String[] {OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE}, null, null, null);
                if (cur != null) {
                    try {
                        if (cur.moveToFirst()) {
                            if (cur.getString(0) != null)
                                name = cur.getString(0);
                            if (!cur.isNull(1))
                                size = cur.getLong(1);
                        }
                    } finally {
                        cur.close();
                    }
                }
            } catch (RuntimeException e) {
                /* no name: its contents tell what it is */
            }
            if (name.isEmpty() && u.getLastPathSegment() != null)
                name = u.getLastPathSegment();
            return new Source(name, false, size > 0 ? size : -1, null, null, u, null);
        }

        Uri uri() {
            if (docUri != null)
                return docUri;
            return file != null ? Uri.fromFile(file) : DocumentsContract.buildDocumentUriUsingTree(treeUri, docId);
        }
    }

    interface Progress {
        void update(String text, long done, long total);
    }

    /** Android TV often has no folder picker, only a "framework package stubs" app that claims
     *  the intent and shows an error, so a stub counts as no picker. */
    static boolean hasFolderPicker(Context c) {
        return hasHandler(c, new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE));
    }

    static boolean hasFilePicker(Context c) {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("*/*");
        return hasHandler(c, i);
    }

    private static boolean hasHandler(Context c, Intent i) {
        try {
            ResolveInfo ri = c.getPackageManager().resolveActivity(i, PackageManager.MATCH_DEFAULT_ONLY);
            if (ri == null || ri.activityInfo == null)
                return false;
            String pkg = ri.activityInfo.packageName;
            if (pkg != null && pkg.toLowerCase(Locale.ROOT).contains("stub")) {
                Log.i("ps11", "picker intent goes to stub " + pkg);
                return false;
            }
        } catch (RuntimeException e) {
            /* can't tell: let the launch itself fail */
        }
        return true;
    }

    static List<Source> listChildren(Context c, Source dir) {
        List<Source> out = new ArrayList<>();
        if (dir.file != null) {
            File[] files = dir.file.listFiles();
            if (files != null)
                for (File f : files)
                    out.add(Source.fromFile(f));
            return out;
        }
        if (dir.treeUri == null)
            return out;
        /* some providers (USB drives, SD cards) throw instead of returning nothing */
        Cursor cur;
        try {
            Uri kids = DocumentsContract.buildChildDocumentsUriUsingTree(dir.treeUri, dir.docId);
            cur = c.getContentResolver().query(kids, new String[] {
                DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                DocumentsContract.Document.COLUMN_MIME_TYPE,
                DocumentsContract.Document.COLUMN_SIZE}, null, null, null);
        } catch (RuntimeException e) {
            Log.w("ps11", "can't list " + dir.name, e);
            return out;
        }
        if (cur == null)
            return out;
        try {
            while (cur.moveToNext()) {
                String name = cur.getString(1);
                if (name == null)
                    continue;
                boolean isDir = DocumentsContract.Document.MIME_TYPE_DIR.equals(cur.getString(2));
                long size = cur.isNull(3) ? -1 : cur.getLong(3);
                if (size == 0 && !isDir)
                    size = -1;
                out.add(new Source(name, isDir, size, dir.treeUri, cur.getString(0), null, null));
            }
        } finally {
            cur.close();
        }
        return out;
    }

    private static boolean hasEnding(String name, String... endings) {
        for (String e : endings)
            if (name.toLowerCase(Locale.ROOT).endsWith(e))
                return true;
        return false;
    }

    /** The files that may be the ROM or have it in them. */
    static final class Job {
        final List<Source> files = new ArrayList<>();

        void add(Source s) {
            /* a picked or shared document may have any name */
            if (s.docUri != null || hasEnding(s.name, ".gbc", ".gb", ".zip"))
                files.add(s);
        }

        void addTree(Context c, Source dir, int depth) {
            if (depth > 6 || files.size() > 5000)
                return;
            for (Source s : listChildren(c, dir)) {
                if (s.isDir)
                    addTree(c, s, depth + 1);
                else
                    add(s);
            }
        }
    }

    static final int ROM_SIZE = 0x80000;
    static final String ROM_SHA1 = "cbedd34a0c6a2f4e58d05f0bb6d54f7cbcda815c";

    /** Looks at each file until one is the ROM, and saves that. Returns null, or an error message for the player. */
    static String copy(Context c, File dest, Job job, Progress p) {
        String problem = null;
        int n = 0;
        for (Source s : job.files) {
            p.update("Looking at " + s.name, n++, job.files.size());
            if (hasEnding(s.name, ".gbc", ".gb") && s.size > 0 && s.size != ROM_SIZE)
                continue;
            byte[] rom;
            InputStream in = null;
            try {
                in = c.getContentResolver().openInputStream(s.uri());
                if (in == null)
                    continue;
                rom = find(new BufferedInputStream(in), 0);
            } catch (IOException | RuntimeException e) {
                /* some providers throw SecurityException or IllegalArgumentException */
                problem = "Couldn't read " + s.name + ": " + (e.getMessage() != null ? e.getMessage() : e.toString());
                continue;
            } finally {
                closeQuietly(in);
            }
            if (rom == null)
                continue;
            try {
                save(rom, dest);
                return null;
            } catch (IOException e) {
                return "Couldn't save the ROM: " + e.getMessage();
            }
        }
        if (problem != null)
            return problem;
        return job.files.isEmpty() ? "No Game Boy Color ROMs and no zips were found there."
            : "Project S-11 (USA) wasn't found there. Other versions, and patched ROMs, don't work.";
    }

    /** The ROM, if the stream is it or a zip that has it. */
    private static byte[] find(InputStream in, int depth) throws IOException {
        in.mark(4);
        byte[] sig = new byte[4];
        int got = read(in, sig);
        in.reset();
        if (got == 4 && sig[0] == 'P' && sig[1] == 'K' && sig[2] == 3 && sig[3] == 4) {
            if (depth > 2)
                return null;
            ZipInputStream z = new ZipInputStream(in);
            ZipEntry e;
            while ((e = z.getNextEntry()) != null) {
                if (e.isDirectory() || !hasEnding(e.getName(), ".gbc", ".gb", ".zip"))
                    continue;
                byte[] rom = find(new BufferedInputStream(new NoClose(z)), depth + 1);
                if (rom != null)
                    return rom;
            }
            return null;
        }
        byte[] data = new byte[ROM_SIZE + 1];
        return read(in, data) == ROM_SIZE && isRom(data) ? Arrays.copyOf(data, ROM_SIZE) : null;
    }

    private static int read(InputStream in, byte[] to) throws IOException {
        int got = 0, r;
        while (got < to.length && (r = in.read(to, got, to.length - got)) > 0)
            got += r;
        return got;
    }

    private static boolean isRom(byte[] data) {
        try {
            MessageDigest d = MessageDigest.getInstance("SHA-1");
            d.update(data, 0, ROM_SIZE);
            StringBuilder hex = new StringBuilder();
            for (byte b : d.digest())
                hex.append(String.format(Locale.ROOT, "%02x", b));
            return hex.toString().equals(ROM_SHA1);
        } catch (NoSuchAlgorithmException e) {
            return false;
        }
    }

    private static void save(byte[] rom, File dest) throws IOException {
        //noinspection ResultOfMethodCallIgnored
        dest.getParentFile().mkdirs();
        File tmp = new File(dest.getPath() + ".part");
        OutputStream out = new FileOutputStream(tmp);
        try {
            out.write(rom);
        } finally {
            out.close();
        }
        //noinspection ResultOfMethodCallIgnored
        dest.delete();
        if (!tmp.renameTo(dest))
            throw new IOException("can't write " + dest.getName());
    }

    /** Stops a ZipInputStream inside another from closing it. */
    private static final class NoClose extends FilterInputStream {
        NoClose(InputStream in) { super(in); }
        @Override public void close() {}
    }

    private static void closeQuietly(Closeable c) {
        if (c != null) {
            try {
                c.close();
            } catch (IOException ignored) {
            }
        }
    }
}
