#pragma once
// Included after Player_Data and the native settings. This centralizes the
// incumbent's parameter selection for both live scans and prospective trials.
inline void Forecast_Build_Parameters(Player_Data_Structure& data, float interval, float accelerate,
    Forecast_Parameters (&models)[Forecast_Selector::Models], bool& arc_used, bool& recent_used)
{
    for (auto& model : models) model = {};
    const float speed = std::hypot(data.Update_Velocity[0],data.Update_Velocity[1]);
    const float turn = Boost_Combat_Policy::Usable_Turn_Rate(data.Prediction_Turn_Rate,
        data.Previous_Turn_Rate,speed,interval,accelerate);
    const float cycle=data.Update_Cycle_Time>0.f ? data.Update_Cycle_Time:(data.Choked_Ticks+1)*interval;
    for (int model=0;model<3;++model)
    {
        models[model].Turn = model==1 ? 0.f:turn;
        Boost_Combat_Policy::Velocity_At_Update(data.Update_Velocity,cycle,
            models[model].Turn,models[model].Velocity);
        models[model].Valid = true;
    }
    auto& baseline = models[0];
    if (std::fabs(turn)<.001f)
    {
        float window[2];
        if (data.Prediction_Motion_Window.Estimate(window))
        { baseline.Velocity[0]=window[0]; baseline.Velocity[1]=window[1]; }
    }
    // r12.9.11: the circle fits (Motion_Arc, Recent_Curve) no longer replace the live forecast. Replayed by bullet ray
    // against his real head over 1,450 extrapolated shots in 13 sessions (6-7 Dec logs): where the client kept this
    // chord turn it matched a plain gated-turn reference (10.7% vs 10.6% within 4.5 units); where an arc replaced it,
    // it fell behind (recent arc 7.4% vs 11.0% of 484, short arc 8.9% vs 13.3% of 135; 48 vs 71 head-radius passes,
    // worse in 1 session, better in 6). The arc is still prepared for the PREDICT MOTION log, and the recent curve
    // stays the selector's shadow model 3.
    data.Prediction_Motion_Arc.Prepare(); arc_used = false; recent_used = false;
    models[3]=models[2];
    models[3].Valid = Interface_Extrapolate_Recent_Curve.Integer==1
        && data.Prediction_Recent_Curve.Select(models[3].Velocity,models[3].Turn,interval,accelerate);
    for(auto& model:models)
        if(!Combat_Angle_Finite(model.Turn) || !Combat_Angle_Finite(model.Velocity[0])
            || !Combat_Angle_Finite(model.Velocity[1]) || !Combat_Angle_Finite(model.Velocity[2]))model.Valid=false;
}
