// Host-side test for the dance-off prompt choice (REVC-50).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -I src/core tests/wii_dance_prompt_test.cpp -o dance_prompt_test
//   ./dance_prompt_test
//
// The prompt picker used GetRandomNumberInRange(0, count - 1).  That helper
// is low + (high - low)*(rand/(MYRAND_MAX + 1)) truncated, so its high bound
// is never returned: with all three prompts free (jump, duck, nod) the nod
// was never asked for, and with two free only the first was ever asked for.
// These checks pin the count-wide roll down over the whole random range
// (0..MYRAND_MAX, MYRAND_MAX = 32767 on the Wii) and every free mask.

#include "DancePrompt.h"

#include <cstdio>

static const int kTestRandMax = 32767;

static void
AllFree(bool free[DANCE_PROMPTS])
{
	for(int i = 0; i < DANCE_PROMPTS; i++)
		free[i] = true;
}

int
main()
{
	int failures = 0;

	// --- all three free: every prompt reachable, including the nod --------
	{
		bool free[DANCE_PROMPTS];
		AllFree(free);
		if(DancePromptCount(free) != DANCE_PROMPTS)
			failures++;
		// The lowest and the highest roll the game can produce.
		if(DancePickPromptFromRandom(free, 0, kTestRandMax) != DANCE_JUMP)
			failures++;
		if(DancePickPromptFromRandom(free, kTestRandMax, kTestRandMax) != DANCE_TWO)
			failures++;
		// The first and last roll of each third.
		if(DancePickPromptFromRandom(free, 10922, kTestRandMax) != DANCE_JUMP)
			failures++;
		if(DancePickPromptFromRandom(free, 10923, kTestRandMax) != DANCE_DUCK)
			failures++;
		if(DancePickPromptFromRandom(free, 21845, kTestRandMax) != DANCE_DUCK)
			failures++;
		if(DancePickPromptFromRandom(free, 21846, kTestRandMax) != DANCE_TWO)
			failures++;
		// Over the whole random range every prompt comes up about a third of
		// the time: the old count-1 roll gave the nod zero.
		int counts[DANCE_PROMPTS] = { 0, 0, 0 };
		for(int r = 0; r <= kTestRandMax; r++){
			const int prompt = DancePickPromptFromRandom(free, r, kTestRandMax);
			if(prompt < 0 || prompt >= DANCE_PROMPTS)
				failures++;
			else
				counts[prompt]++;
		}
		for(int i = 0; i < DANCE_PROMPTS; i++)
			if(counts[i] < 10000)
				failures++;
	}

	// --- two free: both offered, whichever two they are --------------------
	{
		const bool free[DANCE_PROMPTS] = { true, false, true };
		if(DancePromptCount(free) != 2)
			failures++;
		if(DancePickPromptFromRandom(free, 0, kTestRandMax) != DANCE_JUMP)
			failures++;
		if(DancePickPromptFromRandom(free, 16383, kTestRandMax) != DANCE_JUMP)
			failures++;
		if(DancePickPromptFromRandom(free, 16384, kTestRandMax) != DANCE_TWO)
			failures++;
		if(DancePickPromptFromRandom(free, kTestRandMax, kTestRandMax) != DANCE_TWO)
			failures++;
	}
	{
		const bool free[DANCE_PROMPTS] = { false, true, true };
		if(DancePickPromptFromRandom(free, 0, kTestRandMax) != DANCE_DUCK)
			failures++;
		if(DancePickPromptFromRandom(free, kTestRandMax, kTestRandMax) != DANCE_TWO)
			failures++;
	}
	{
		const bool free[DANCE_PROMPTS] = { true, true, false };
		if(DancePickPromptFromRandom(free, 0, kTestRandMax) != DANCE_JUMP)
			failures++;
		if(DancePickPromptFromRandom(free, kTestRandMax, kTestRandMax) != DANCE_DUCK)
			failures++;
	}

	// --- one free, and none free ------------------------------------------
	{
		const bool onlyNod[DANCE_PROMPTS] = { false, false, true };
		if(DancePickPromptFromRandom(onlyNod, 0, kTestRandMax) != DANCE_TWO)
			failures++;
		if(DancePickPromptFromRandom(onlyNod, kTestRandMax, kTestRandMax) != DANCE_TWO)
			failures++;
		const bool none[DANCE_PROMPTS] = { false, false, false };
		if(DancePromptCount(none) != 0)
			failures++;
		if(DancePickPromptFromRandom(none, 0, kTestRandMax) != -1)
			failures++;
		if(DancePickPromptFromRandom(none, kTestRandMax, kTestRandMax) != -1)
			failures++;
	}

	// --- out-of-range rolls are clamped to a real prompt -------------------
	{
		bool free[DANCE_PROMPTS];
		AllFree(free);
		if(DancePickPromptFromRandom(free, -5, kTestRandMax) != DANCE_JUMP)
			failures++;
		if(DancePickPromptFromRandom(free, kTestRandMax + 100, kTestRandMax) != DANCE_TWO)
			failures++;
	}

	if(failures == 0)
		std::printf("dance prompt tests: all passed\n");
	else
		std::printf("dance prompt tests: %d failure(s)\n", failures);
	return failures == 0 ? 0 : 1;
}
