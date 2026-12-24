#ifndef __GTA_DANCEPROMPT_H__
#define __GTA_DANCEPROMPT_H__

// Dance-off prompt choice (REVC-50).
//
// The three prompts are jump, duck and the nod.  A prompt the player is
// already holding is not offered: a button that is down has no edge left to
// give, so the prompt would be a miss the player could not have avoided --
// and the dance is armed by ducking, which is one of the three.  If every
// prompt is held there is no prompt at all, which is the point: holding the
// mash does not score.
//
// The old picker called CGeneral::GetRandomNumberInRange(0, count - 1).
// That function is low + (high - low)*(rand/(MYRAND_MAX + 1)) truncated, so
// its high bound is never returned (the same convention as every other
// caller in the game, e.g. GetRandomNumberInRange(0, ARRAY_SIZE(array))).
// With three free prompts only 0 and 1 could come up -- the nod was never
// asked for on a clean pad -- and with two free only the first was ever
// asked for.
//
// Kept as plain functions in their own header so the host test in
// tests/wii_dance_prompt_test.cpp checks the same selection the mode uses.

enum eDancePrompt
{
	DANCE_JUMP,
	DANCE_DUCK,
	DANCE_TWO,
	DANCE_PROMPTS
};

inline int
DancePromptCount(const bool free[DANCE_PROMPTS])
{
	int count = 0;
	for(int i = 0; i < DANCE_PROMPTS; i++)
		if(free[i])
			count++;
	return count;
}

// Pick one of the free prompts from a raw random value in 0..randomMax
// inclusive (CGeneral::GetRandomNumber() with MYRAND_MAX).  A uniform value
// over 0..randomMax maps to the count free prompts with no gap at the top.
inline int
DancePickPromptFromRandom(const bool free[DANCE_PROMPTS], int randomValue, int randomMax)
{
	const int count = DancePromptCount(free);
	if(count == 0)
		return -1;
	if(randomMax < 0)
		randomMax = 0;
	if(randomValue < 0)
		randomValue = 0;
	if(randomValue > randomMax)
		randomValue = randomMax;
	const float roll = (float)randomValue/(float)(randomMax + 1);
	int pick = (int)(roll*(float)count);
	if(pick >= count)
		pick = count - 1;
	for(int i = 0; i < DANCE_PROMPTS; i++){
		if(!free[i])
			continue;
		if(pick == 0)
			return i;
		pick--;
	}
	return -1;
}

#endif
