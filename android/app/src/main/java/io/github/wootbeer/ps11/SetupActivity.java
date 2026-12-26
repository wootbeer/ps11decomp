package io.github.wootbeer.ps11;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ActivityNotFoundException;
import android.content.DialogInterface;
import android.content.Intent;
import android.graphics.Color;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.text.InputType;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;
import java.util.ArrayList;
import java.util.List;

/** First screen: asks for the player's own ROM and copies it into the app, then starts the game.
 *  Skipped once it is there, unless opened with EXTRA_PICK (the launcher shortcut "Change the game file"). */
public class SetupActivity extends Activity {
    static final String EXTRA_PICK = "pick";
    static final int PICK_FILES = 1, PICK_FOLDER = 2;

    Button first;
    TextView progressText;
    ProgressBar progressBar;
    boolean busy;

    File rom() { return new File(getFilesDir(), "gamefiles/ps11.gbc"); }

    boolean haveRom() { return rom().length() == Importer.ROM_SIZE; }

    /** Gamepad A or Start clicks, B goes back. Some handhelds' firmware doesn't do this itself. */
    @Override
    public boolean dispatchKeyEvent(KeyEvent e) {
        int k = e.getKeyCode();
        boolean press = k == KeyEvent.KEYCODE_BUTTON_A || k == KeyEvent.KEYCODE_BUTTON_START;
        if (!press && k != KeyEvent.KEYCODE_BUTTON_B)
            return super.dispatchKeyEvent(e);
        if (e.getAction() == KeyEvent.ACTION_UP && e.getRepeatCount() == 0) {
            if (k == KeyEvent.KEYCODE_BUTTON_B) {
                onBackPressed();
            } else if (!busy) {
                View v = getCurrentFocus();
                if (v == null && first != null)
                    v = first;
                if (v != null)
                    v.performClick();
            }
        }
        return true;
    }

    @Override
    public void onBackPressed() {
        if (!busy)
            super.onBackPressed();
    }

    @Override
    protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        Intent in = getIntent();
        boolean shared = Intent.ACTION_SEND.equals(in.getAction()) || Intent.ACTION_SEND_MULTIPLE.equals(in.getAction());
        if (haveRom() && !shared && !in.getBooleanExtra(EXTRA_PICK, false)) {
            startGame();
            return;
        }
        showPicker(null);

        /* files shared to the app (Share > Project S-11) */
        if (shared) {
            List<Uri> uris = new ArrayList<>();
            if (Intent.ACTION_SEND.equals(in.getAction())) {
                Uri u = in.getParcelableExtra(Intent.EXTRA_STREAM);
                if (u == null)
                    u = in.getData();
                if (u != null)
                    uris.add(u);
            } else {
                List<Uri> l = in.getParcelableArrayListExtra(Intent.EXTRA_STREAM);
                if (l != null)
                    uris.addAll(l);
            }
            if (!uris.isEmpty())
                importDocuments(uris);
        }
    }

    int dp(float v) { return (int) (v * getResources().getDisplayMetrics().density); }

    void showPicker(String error) {
        busy = false;
        int pad = dp(24);
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(pad, pad, pad, pad);
        box.setGravity(Gravity.CENTER_HORIZONTAL);

        TextView title = new TextView(this);
        title.setText("Project S-11");
        title.setTextSize(26);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        title.setGravity(Gravity.CENTER);
        box.addView(title);

        TextView info = new TextView(this);
        info.setTextSize(16);
        info.setGravity(Gravity.CENTER);
        info.setPadding(0, pad / 2, 0, pad / 2);
        info.setText("The game doesn't come with this app. You need the ROM of your own copy of Project S-11 "
            + "(USA, Game Boy Color).\n\n"
            + "Choose the file, a zip with it, or the folder it is in: subfolders and zips are searched too. "
            + "This is only needed once."
            + (haveRom() ? "\n\nThe ROM is already there. A new one replaces it." : ""));
        box.addView(info);

        if (error != null) {
            TextView err = new TextView(this);
            err.setText(error);
            err.setTextSize(16);
            err.setTextColor(Color.rgb(255, 120, 120));
            err.setGravity(Gravity.CENTER);
            err.setPadding(0, 0, 0, pad / 2);
            box.addView(err);
        }

        first = null;
        if (Importer.hasFilePicker(this))
            addButton(box, "Choose the ROM or its zip", new View.OnClickListener() {
                public void onClick(View v) { openFilePicker(); }
            });
        addButton(box, "Choose a folder", new View.OnClickListener() {
            public void onClick(View v) { openFolderPicker(); }
        });
        /* always offered: some pickers open but only show an error */
        addButton(box, "Type a folder's path", new View.OnClickListener() {
            public void onClick(View v) { showTypedFolderDialog(); }
        });
        addButton(box, "Share a log of a problem", new View.OnClickListener() {
            public void onClick(View v) { startActivity(new Intent(SetupActivity.this, LogActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)); }
        });
        if (haveRom())
            addButton(box, "Play", new View.OnClickListener() {
                public void onClick(View v) { startGame(); }
            });

        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.addView(box);
        setContentView(scroll);
        /* so the d-pad works on handhelds and TVs */
        if (first != null)
            first.requestFocus();
    }

    void addButton(LinearLayout box, String text, View.OnClickListener l) {
        Button b = new Button(this);
        b.setText(text);
        b.setAllCaps(false);
        b.setOnClickListener(l);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(dp(320), LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(4);
        box.addView(b, lp);
        if (first == null)
            first = b;
    }

    void showProgress() {
        busy = true;
        int pad = dp(48);
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setGravity(Gravity.CENTER);
        box.setPadding(pad, pad, pad, pad);

        progressBar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progressBar.setMax(1000);
        progressBar.setIndeterminate(true);
        box.addView(progressBar, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT,
            LinearLayout.LayoutParams.WRAP_CONTENT));

        progressText = new TextView(this);
        progressText.setText("Looking for the ROM...");
        progressText.setTextSize(16);
        progressText.setGravity(Gravity.CENTER);
        progressText.setPadding(0, dp(16), 0, 0);
        box.addView(progressText);
        setContentView(box);
    }

    void setProgress(final String text, final long done, final long total) {
        runOnUiThread(new Runnable() {
            public void run() {
                if (progressText != null && text != null)
                    progressText.setText(text);
                if (progressBar != null && total > 0) {
                    progressBar.setIndeterminate(false);
                    progressBar.setProgress((int) Math.min(1000, done * 1000 / total));
                }
            }
        });
    }

    void startGame() {
        startActivity(new Intent(this, GameActivity.class));
        finish();
    }

    void openFilePicker() {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("*/*");
        i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
        try {
            startActivityForResult(i, PICK_FILES);
        } catch (ActivityNotFoundException e) {
            showTypedFolderDialog();
        }
    }

    void openFolderPicker() {
        if (!Importer.hasFolderPicker(this)) {
            showTypedFolderDialog();
            return;
        }
        try {
            startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), PICK_FOLDER);
        } catch (ActivityNotFoundException e) {
            showTypedFolderDialog();
        }
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (result != RESULT_OK || data == null)
            return;     /* cancelled */
        if (request == PICK_FOLDER) {
            if (data.getData() != null) {
                final Importer.Source root = Importer.Source.fromTree(data.getData());
                run(new Finder() {
                    public void find(Importer.Job job) { job.addTree(SetupActivity.this, root, 0); }
                });
            }
            return;
        }
        List<Uri> uris = new ArrayList<>();
        if (data.getClipData() != null) {
            for (int i = 0; i < data.getClipData().getItemCount(); i++)
                uris.add(data.getClipData().getItemAt(i).getUri());
        } else if (data.getData() != null) {
            uris.add(data.getData());
        }
        importDocuments(uris);
    }

    void importDocuments(final List<Uri> uris) {
        run(new Finder() {
            public void find(Importer.Job job) {
                for (Uri u : uris)
                    job.add(Importer.Source.fromDocument(SetupActivity.this, u));
            }
        });
    }

    /** For devices with no folder picker (Android TV). Most folders need "All files access",
     *  but the app's own external folder doesn't. */
    void showTypedFolderDialog() {
        final File appDir = getExternalFilesDir(null);
        final EditText input = new EditText(this);
        input.setSingleLine(true);
        input.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        input.setText(Environment.getExternalStorageDirectory().getPath());
        input.setSelection(input.getText().length());

        String msg = "Type the path of the folder with your ROM or its zip.\n\n"
            + "Most folders need \"All files access\" (button below). Or copy it with adb "
            + "to the app's own folder:\n"
            + (appDir != null ? appDir.getPath() : "(unavailable)");

        AlertDialog.Builder b = new AlertDialog.Builder(this);
        b.setTitle("Folder path");
        b.setMessage(msg);
        b.setView(input);
        b.setPositiveButton("Copy", null);
        b.setNeutralButton("All files access", null);
        b.setNegativeButton("Cancel", null);
        final AlertDialog dialog = b.create();
        dialog.show();
        /* listeners set after show() so the dialog stays open on an error */
        dialog.getButton(DialogInterface.BUTTON_POSITIVE).setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) {
                final File dir = new File(input.getText().toString().trim());
                if (!dir.isDirectory() || dir.listFiles() == null) {
                    Toast.makeText(SetupActivity.this, dir.isDirectory()
                        ? "Can't read that folder: allow \"All files access\" first."
                        : "That folder doesn't exist.", Toast.LENGTH_LONG).show();
                    return;
                }
                dialog.dismiss();
                run(new Finder() {
                    public void find(Importer.Job job) {
                        job.addTree(SetupActivity.this, Importer.Source.fromFile(dir), 0);
                    }
                });
            }
        });
        dialog.getButton(DialogInterface.BUTTON_NEUTRAL).setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) { requestAllFilesAccess(); }
        });
        dialog.getButton(DialogInterface.BUTTON_NEGATIVE).setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) { dialog.dismiss(); }
        });
    }

    void requestAllFilesAccess() {
        if (Build.VERSION.SDK_INT >= 30) {
            if (Environment.isExternalStorageManager()) {
                Toast.makeText(this, "All files access is already allowed.", Toast.LENGTH_SHORT).show();
                return;
            }
            try {
                startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                    Uri.parse("package:" + getPackageName())));
                return;
            } catch (RuntimeException e) {
                /* try the general list */
            }
            try {
                startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
                return;
            } catch (RuntimeException ignored) {
            }
            Toast.makeText(this, "Can't open the settings. Allow it with: adb shell appops set --uid "
                + getPackageName() + " MANAGE_EXTERNAL_STORAGE allow", Toast.LENGTH_LONG).show();
        } else if (Build.VERSION.SDK_INT >= 23) {
            requestPermissions(new String[] {"android.permission.READ_EXTERNAL_STORAGE"}, 3);
        }
    }

    interface Finder {
        void find(Importer.Job job);
    }

    void run(final Finder finder) {
        showProgress();
        new Thread(new Runnable() {
            public void run() {
                String error;
                try {
                    Importer.Job job = new Importer.Job();
                    finder.find(job);
                    error = Importer.copy(SetupActivity.this, rom(), job, new Importer.Progress() {
                        public void update(String text, long done, long total) { setProgress(text, done, total); }
                    });
                } catch (RuntimeException e) {
                    error = "Couldn't copy the ROM: " + e;
                }
                final String result = error;
                runOnUiThread(new Runnable() {
                    public void run() { finished(result); }
                });
            }
        }).start();
    }

    void finished(String error) {
        LogActivity.noteSetup(this, error == null ? "The ROM was copied" : error);
        if (error == null)
            startGame();
        else
            showPicker(error);
    }
}
