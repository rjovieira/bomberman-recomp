package com.bombermanrecomp;

import org.libsdl.app.SDLActivity;

/* SDL's activity, loading libSDL3.so and libmain.so (the recompiled game). */
public class BombermanActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL3", "main" };
    }
}
