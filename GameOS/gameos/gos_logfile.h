#ifndef GOS_LOGFILE_H
#define GOS_LOGFILE_H

// The player's log, mc2.log (gos_logfile.cpp). Not used by automated runs
// (smoke, bench, UI walks), which take the game's output from the terminal.

// Sends stdout and stderr to mc2.log in the config folder, the last run's log
// kept as mc2.previous.log, and copies both on to where stdout was going, so
// the terminal still shows them. MC2_LOG_FILE=0 turns it off. For the start
// of main, before anything is printed. A last run that crashed, stopped or
// ended without a trace also has its log kept in crashes/ (CRASH-BUNDLE.md).
void gos_LogFileStart();

// Android, where stdout goes to mc2.log already (android_prepare): keeps the
// last run's log as mc2.previous.log, and in crashes/ as gos_LogFileStart
// does. Call before the file is opened.
void gos_LogFileKeepPrevious();

// Before the game starts itself again in a new run (the main menu's MODS):
// the last lines on to the terminal, then stdout and stderr back where they
// were going, and the log's own descriptors closed on exec. The new run's
// gos_LogFileStart then begins as this one did, instead of taking this run's
// file for its terminal.
void gos_LogFileHandOver();

// Writes a line with the game's version and the time, for telling logs apart
// and naming the crash files, and what the start kept of the last run.
void gos_LogFileHeader();

// The last line of a run that ends normally ("[LOG] closed, exit code <n>"):
// without it, the next start takes the run to have ended without a trace.
void gos_LogFileClosed(int exitCode);

// A crash adds the signal (or Windows exception) and the stack to the log,
// and on Windows, for a player's run, a minidump in crashes/, then carries on
// to whatever would have happened without it. After gos_LogFileHeader.
void gos_LogFileCatchCrashes();

// The stall watchdog (STALL-DUMP.md): a thread that, when the main loop has
// not beaten for MC2_STALL_SECONDS (20; 0 off), logs it and where the main
// thread is (Windows: a minidump of every thread), and when it is over. Not
// while a debugger is attached. Start after gos_LogFileCatchCrashes, from the main thread;
// beat once a pass of the main loop.
void gos_StallWatchStart();
void gos_StallWatchBeat();

#endif // GOS_LOGFILE_H
