#pragma once
// Emscripten kennt prctl nicht; JUCE benennt damit nur Threads, die es im Browser nicht gibt.
#define PR_SET_NAME 15
static inline int prctl (int, ...) { return 0; }
