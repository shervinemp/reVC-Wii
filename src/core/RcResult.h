#ifndef __GTA_RCRESULT_H__
#define __GTA_RCRESULT_H__

// Toy race result at the match cap (REVC-45).
//
// A race that reaches kRcMatchCapMs is decided by how far round the course
// each racer is: progress = lap * gates + nextGate.  A racer who is not in a
// toy has progress -1.  The rule matches the other matches' draw rule:
//   * a unique best progress above 0 wins (winner = that player, pay = true);
//   * a shared best progress above 0 is a draw (winner = -1, tie = true,
//     pay = true, no trophy);
//   * nobody past the first gate (best progress 0) is nobody racing
//     (winner = -1, tie = false, pay = false).
// The old code took the first racer with the best progress, so four racers
// who never moved gave player 1 the trophy and the whole pot.
//
// Kept as a plain function in its own header so the host test in
// tests/wii_rc_result_test.cpp checks the same rule the mode uses.
struct RcTimeCapResult
{
	int winner;
	int bestProgress;
	bool tie;
	bool pay;
};

inline RcTimeCapResult RcResultAtTimeCap(const int *progress, int count)
{
	RcTimeCapResult out = { -1, 0, false, false };
	bool any = false;
	for(int i = 0; i < count; i++){
		if(progress[i] < 0)
			continue;
		any = true;
		if(progress[i] > out.bestProgress){
			out.bestProgress = progress[i];
			out.winner = i;
			out.tie = false;
		}else if(progress[i] == out.bestProgress && progress[i] > 0){
			out.tie = true;
			out.winner = -1;
		}
	}
	if(!any || out.bestProgress <= 0){
		out.winner = -1;
		out.tie = false;
		out.pay = false;
	}else if(out.tie){
		out.winner = -1;
		out.pay = true;
	}else{
		out.pay = true;
	}
	return out;
}

#endif
