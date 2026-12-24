# Rules for working on xuse-rt

1. **Do not guess.** Every behaviour comes from the original exe (disassembled or decompiled, which does not go in the repo) or from a measurement.
2. **Cite** the original's function or address in each handler. What is not known is marked `PENDIENTE` and says what is left to look at.
3. **No spoilers**: whoever directs the project has not played the game. No script text, no names of scenes or internal files, no descriptions
   of images; not in logs, commits or reports either. Only numbers.
4. **No game files** in the repo, nor tables copied from it: they are read from the installation.
5. C11, without warnings with `-Wall -Wextra`. No POSIX or Win32 in `src/`. Code comments, messages and commits in Spanish; documentation in English.
6. `Estado` holds no pointers: it is copied whole when opening a sub-scene and when saving.
7. Before calling something done: `make test`, `make asan` and `make comparar`, with the numbers in the report. `make comparar` runs the
   interpreter against traces recorded from the original: a difference is our error until proven otherwise.
8. Do not open the original game or the gamepad of whoever works on the machine. Local commits; whoever directs the project decides the push.
