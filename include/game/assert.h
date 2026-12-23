#ifndef GAME_ASSERT_H
#define GAME_ASSERT_H

// What is left of an assert in a release build. The compiler still aligns the
// next label and moves no instruction across it
// (docs/compiler-survey.md#branch-target-alignment).
#define GAME_ASSERT() do {} while (0)

#endif
