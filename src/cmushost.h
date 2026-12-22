#pragma once

// Runs cmus on a terminal of its own that nobody sees, until cmus quits or
// the X session ends. Returns the exit code.
int hostCmus();
