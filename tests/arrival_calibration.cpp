// v7.6.33: per-opponent elapsed shift of the packet-arrival model (src/prediction/Arrival_Calibration.hpp)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../src/prediction/Arrival_Calibration.hpp"

using namespace Boost_Combat_Policy;

static void Check(bool ok, const char* name)
{
	if (!ok) { std::printf("FAIL %s\n", name); std::exit(1); }
}

__declspec(noinline) void Inject_NaN(float* value)
{
    volatile unsigned bits=0x7fc00000u;unsigned observed=bits;std::memcpy(value,&observed,4);
}

static int Likeliest(const float* C, float Age, float Sigma, int Elapsed)
{
	float Last[Arrival_Maximum_Ticks + 1], P[9];
	Last_Arrival(C, Age, Sigma, Elapsed, Last, P);
	int Best = 0;
	for (int K = 1; K < 9; ++K) if (P[K] > P[Best]) Best = K;
	return Best;
}

int main()
{
	// His groups: ten-tick packets
	unsigned char History[32];
	for (int Index = 0; Index < 32; ++Index) History[Index] = 10;
	float C[Arrival_Maximum_Cycle + 1];
	Cycle_Distribution(History, 32, C);

	Arrival_Calibration Calibration;
	Check(Calibration.Shift() == 0 && Calibration.Margin() == 0.f, "no checks, no shift");
    float invalid=0.f;Inject_NaN(&invalid);
    Calibration.Observe(C,invalid,.9f,27,2);Calibration.Observe(C,1.f,invalid,27,2);
    Calibration.Observe(C,-1.f,.9f,27,2);Calibration.Observe(C,1.f,-1.f,27,2);
    Check(Calibration.Checks==0,"nonfinite and negative timing cannot poison learned scores under fast math");

	// The model's own count at elapsed 27 is 2; reality keeps showing one more (the 27 Nov under-count)
	const int Model = Likeliest(C, 1.f, .9f, 27);
	Check(Model == 2, "model counts two ten-tick packets in 27 ticks");
	Calibration.Observe(C, 1.f, .9f, 27, Model + 1);
	Calibration.Observe(C, 1.f, .9f, 27, Model + 1);
	Check(Calibration.Shift() == 0, "fewer than three checks keep the shift at zero");
	Calibration.Observe(C, 1.f, .9f, 27, Model + 1);
	const int Shift = Calibration.Shift();
	Check(Shift > 0 && Calibration.Margin() > 0.f, "a consistent under-count learns a positive shift");
	Check(Likeliest(C, 1.f, .9f, 27 + Shift) == Model + 1, "the shifted model predicts the observed count");

	// Agreement brings it back: decayed scores let recent checks win
	for (int Index = 0; Index < 12; ++Index) Calibration.Observe(C, 1.f, .9f, 27, Model);
	Check(Calibration.Shift() == 0, "checks that agree with the model return the shift to zero");

	// A model that already agrees never shifts
	Arrival_Calibration Steady;
	for (int Index = 0; Index < 10; ++Index) Steady.Observe(C, 1.f, .9f, 27, Model);
	Check(Steady.Shift() == 0, "an agreeing model is left alone");

	// Invalid inputs are ignored
	Arrival_Calibration Invalid;
	Invalid.Observe(C, 1.f, .9f, 0, 1);
	Invalid.Observe(C, 1.f, .9f, Arrival_Maximum_Ticks + 1, 1);
	Invalid.Observe(C, 1.f, .9f, 20, -1);
	Check(Invalid.Checks == 0, "out-of-range checks are not graded");

	// Eight or more packets share the last bucket
	Arrival_Calibration Many;
	for (int Index = 0; Index < 4; ++Index) Many.Observe(C, 1.f, .9f, 60, 12);
	Check(Many.Checks == 4 && Many.Shift() >= 0 && Many.Shift() < Arrival_Calibration::Shifts, "large counts stay in range");

	// The grader: updates up to the shot's server time count, the first later one grades the shot
	{
		Arrival_Grader Grader;
		Arrival_Calibration Learned;
		Grader.Add(C, 1.f, .9f, 27, 10.00f, 10.27f, 5.f);   // his update at sim 10.00, my shot runs at 10.27
		Grader.Add(C, 1.f, .9f, 26, 10.00f, 10.26f, 5.01f); // the next shot of the burst
		Check(Grader.Open() == 2, "both shots of the burst are pending");
		Check(Grader.On_Update(9.99f, 5.1f, Learned) == 0 && Grader.Open() == 2, "an older update grades nothing");
		Check(Grader.On_Update(10.10f, 5.1f, Learned) == 0, "an update before the shots counts as a packet");
		Check(Grader.On_Update(10.20f, 5.2f, Learned) == 0, "a second one too");
		Check(Grader.On_Update(10.20f, 5.2f, Learned) == 0, "the same update again is not a new packet");
		Check(Grader.On_Update(10.30f, 5.3f, Learned) == 2 && Grader.Open() == 0 && Learned.Checks == 2,
			"the first update past the shots grades both");
		Check(Grader.Ring[0].Packets == 2 && Grader.Ring[1].Packets == 2, "two packets came before each shot ran");

		Grader.Add(C, 1.f, .9f, 27, 20.f, 20.27f, 6.f);
		Check(Grader.On_Update(20.5f, 7.6f, Learned) == 0 && Grader.Open() == 0 && Learned.Checks == 2,
			"nothing is graded after 1.5 s");
		Grader.Add(C, 1.f, .9f, 27, 20.f, 20.27f, 6.f);
		Grader.Reset();
		Check(Grader.Open() == 0, "a reset drops pending shots");

		for (int Index = 0; Index < Arrival_Grader::Capacity + 3; ++Index)
			Grader.Add(C, 1.f, .9f, 27, 30.f, 30.27f, 8.f);
		Check(Grader.Open() == Arrival_Grader::Capacity, "the ring keeps the newest shots");
	}

    Arrival_Calibration boundary;boundary.Checks=6;
    boundary.Score[0]=-10;boundary.Score[1]=boundary.Score[2]=boundary.Score[3]=-9;
    boundary.Score[4]=-6;boundary.Score[5]=-2;boundary.Score[6]=-3;
    boundary.Boundary_Under_History=3;
    Check(boundary.Shift()==4,"extended timing requires three of four boundary under-counts");
    boundary.Boundary_Under_History=7;
    Check(boundary.Shift()==8&&boundary.Margin()==8.f,"saturated and corroborated bank maps the eight-tick hypothesis correctly");
    boundary.Score[0]=-1;
    Check(boundary.Shift()==0,"extension cannot bypass an ordinary winning hypothesis");
	std::puts("PASS arrival calibration: delayed confidence, guarded boundary extension, recovery, invalid inputs, per-shot grading");
}
