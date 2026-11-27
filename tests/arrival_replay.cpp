// v7.6.33: prequential replay of the arrival shift (src/prediction/Arrival_Calibration.hpp) on graded forecast shots
// extracted by tests/arrival_replay_extract.py. Every shot is scored with the shift learned from earlier shots at the
// same opponent in the same session, then learned from. "check window" limits learning to one shot per target per
// window, as the one-at-a-time PREDICT CHECK would (0 = every shot, what the client's Arrival_Grader does).
// Not part of run_checks.ps1: it needs the extracted log rows.
#define _CRT_SECURE_NO_WARNINGS
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
#include "../src/prediction/Arrival_Calibration.hpp"

using namespace Boost_Combat_Policy;

struct Row { std::string Session; int Target; float Age; int Elapsed, Packets; float Lead, Real; std::vector<int> Groups; };

static int Likeliest(const float* C, float Age, int Elapsed)
{
	float Last[Arrival_Maximum_Ticks + 1], P[9];
	Last_Arrival(C, Age, .9f, (std::min)(Elapsed, Arrival_Maximum_Ticks), Last, P);
	int Best = 0;
	for (int K = 1; K < 9; ++K) if (P[K] > P[Best]) Best = K;
	return Best;
}

int main(int argc, char** argv)
{
	if (argc < 2) { std::puts("usage: arrival_replay ROWS.txt"); return 2; }
	FILE* File = std::fopen(argv[1], "r");
	if (!File) { std::puts("cannot open rows"); return 2; }
	std::vector<Row> Rows; char Session[64];
	while (std::fscanf(File, "%63s", Session) == 1)
	{
		Row R; R.Session = Session; int Count = 0;
		if (std::fscanf(File, "%d %f %d %d %f %f %d", &R.Target, &R.Age, &R.Elapsed, &R.Packets, &R.Lead, &R.Real, &Count) != 7) break;
		R.Groups.resize((std::min)(Count, 32));
		for (int& G : R.Groups) std::fscanf(File, "%d", &G);
		Rows.push_back(R);
	}
	std::printf("{\n  \"rows\": %zu,\n  \"windows\": [\n", Rows.size());
	const float Windows[] = { 0.f, .35f, .7f, 1.5f };
	for (int W = 0; W < 4; ++W)
	{
		std::map<std::string, Arrival_Calibration> Calibrations; std::map<std::string, float> Last_Learned;
		double Loss = 0, Base = 0, Recent_Loss = 0, Recent_Base = 0; int N = 0, Right = 0, Base_Right = 0, Learned = 0, Recent = 0;
		for (const Row& R : Rows)
		{
			if (R.Elapsed < 1 || R.Elapsed + Arrival_Calibration::Shifts - 1 > Arrival_Maximum_Ticks) continue;
			unsigned char History[32]; const int Count = (int)R.Groups.size();
			for (int I = 0; I < Count; ++I) History[I] = (unsigned char)R.Groups[I];
			float C[Arrival_Maximum_Cycle + 1]; Cycle_Distribution(History, Count, C);
			const std::string Key = R.Session + "#" + std::to_string(R.Target);
			Arrival_Calibration& Calibration = Calibrations[Key];
			const int Shift = Calibration.Shift();
			const double L = -std::log((std::max)(1e-4f, Arrival_Calibration::Packet_Chance(C, R.Age, .9f, R.Elapsed + Shift, R.Packets)));
			const double L0 = -std::log((std::max)(1e-4f, Arrival_Calibration::Packet_Chance(C, R.Age, .9f, R.Elapsed, R.Packets)));
			Loss += L; Base += L0; ++N;
			Right += Likeliest(C, R.Age, R.Elapsed + Shift) == (std::min)(R.Packets, 8);
			Base_Right += Likeliest(C, R.Age, R.Elapsed) == (std::min)(R.Packets, 8);
			if (R.Session >= "2026-11-27") { Recent_Loss += L; Recent_Base += L0; ++Recent; }
			auto It = Last_Learned.find(Key);
			if (It == Last_Learned.end() || R.Real - It->second > Windows[W] || R.Real < It->second)
			{ Calibration.Observe(C, R.Age, .9f, R.Elapsed, R.Packets); Last_Learned[Key] = R.Real; ++Learned; }
		}
		std::printf("    {\"check_window_s\": %.2f, \"scored\": %d, \"learned_from\": %d, \"log_loss\": %.3f, \"baseline_log_loss\": %.3f, \"count_right\": %.3f, \"baseline_count_right\": %.3f, \"recent_27nov_rows\": %d, \"recent_log_loss\": %.3f, \"recent_baseline_log_loss\": %.3f}%s\n",
			Windows[W], N, Learned, Loss / N, Base / N, (double)Right / N, (double)Base_Right / N, Recent, Recent ? Recent_Loss / Recent : 0., Recent ? Recent_Base / Recent : 0., W < 3 ? "," : "");
	}
	std::puts("  ],\n  \"limits\": \"Client grading (simulation times against my tickbase), not server truth; packet-count fit, not head hits.\"\n}");
}
