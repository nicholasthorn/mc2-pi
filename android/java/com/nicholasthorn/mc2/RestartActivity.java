package com.nicholasthorn.mc2;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.os.Process;

import java.io.File;

/**
 * Starts the game again in a new process (the main menu's MODS: the mods are
 * bound once, at start; planning/future-features/QUEST-ONE-APP.md). It runs
 * in its own process (":restart" in the manifest) and shows nothing: it
 * makes sure the game's process has ended, starts MC2Activity and ends its
 * own process. Started by MC2Activity.restartApp() while the game is in
 * front, so it may start the next activity, which a background start may not.
 */
public class RestartActivity extends Activity {
    static final String EXTRA_PID = "com.nicholasthorn.mc2.GAME_PID";

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        int pid = getIntent().getIntExtra(EXTRA_PID, 0);
        if (pid > 0 && pid != Process.myPid()) {
            Process.killProcess(pid);
            // a singleInstance activity of a process still going would take
            // the start instead of a new one: wait (2 s at most) for it to go
            File proc = new File("/proc/" + pid);
            for (int i = 0; i < 40 && proc.exists(); ++i) {
                try {
                    Thread.sleep(50);
                } catch (InterruptedException e) {
                    break;
                }
            }
        }
        Intent game = new Intent(this, MC2Activity.class);
        game.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
        startActivity(game);
        finish();
        Runtime.getRuntime().exit(0);
    }
}
