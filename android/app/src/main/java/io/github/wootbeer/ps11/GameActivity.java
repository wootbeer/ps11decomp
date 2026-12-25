package io.github.wootbeer.ps11;

import org.libsdl.app.SDLActivity;

/** The game (libmain.so). Reads the ROM SetupActivity copied to files/gamefiles. */
public class GameActivity extends SDLActivity {
    /** The game's variables are set once, when the library is loaded: the next start needs a new process. */
    @Override
    protected void onDestroy() {
        super.onDestroy();
        if (isFinishing())
            System.exit(0);
    }
}
