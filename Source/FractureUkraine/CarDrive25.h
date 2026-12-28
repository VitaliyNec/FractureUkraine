#pragma once
#include <cmath>
#include <algorithm>

struct FCarDrive25 {
    double Speed = 0.0;  // signed cm/s
    double Side  = 0.0;  // cm/s rightward slip
    double Steer = 0.0;  // rad
    double Roll  = 0.0;  // deg, + right down
    double Pitch = 0.0;  // deg, + nose up

    double Step(double dt, double throttle, double steer, bool brake, bool van) {
        const double L   = 284.0;
        const double ms  = van ? 1500.0 : 2400.0;   // max fwd
        const double mr  = van ? -450.0 : -750.0;   // max rev
        const double eng = van ? 340.0  : 620.0;    // accel

        // --- longitudinal ---
        double a = 0.0;
        if (throttle > 0.0)
            a += throttle * eng * (1.0 - std::max(0.0, Speed) / ms);
        if (throttle < 0.0) {
            if (Speed > 1.0)
                a += throttle * eng * 1.6;                       // brake first
            else
                a += throttle * eng * (1.0 - std::min(0.0, Speed) / mr); // reverse
        }
        if (brake)
            a += (Speed > 0.0 ? -1.0 : Speed < 0.0 ? 1.0 : 0.0) * 900.0;
        a -= 0.000035 * Speed * std::abs(Speed);                  // aero drag
        if (std::abs(Speed) > 0.1 && throttle == 0.0)
            a -= std::copysign(36.0 * (van ? 1.4 : 1.0), Speed); // rolling

        if(brake)a=Speed>0?-980.:Speed<0?980.:0.;
        const double prev=Speed;
        Speed += a * dt;
        if((brake||throttle==0.)&&prev*Speed<=0.)Speed=0.;
        if(brake&&Speed==0.)a=0.;
        Speed = std::clamp(Speed, mr, ms);
        if (throttle == 0.0 && !brake && std::abs(Speed) < 3.0) // anti-osc zero
            if ((Speed *= 1.0 - 6.0 * dt), std::abs(Speed) < 0.5) Speed = 0.0;

        // --- speed-sensitive steering ---
        const double v = std::abs(Speed);
        const double gain = 1.0 / (1.0 + v / 900.0) * (van ? 0.8 : 1.0);
        const double eff = steer * .62 * gain;
        Steer += (eff - Steer) * std::min(1.0, 10.0 * dt);

        // --- yaw (bicycle model), right positive ---
        const double yaw = (Speed / L) * std::tan(Steer) * dt;

        // --- lateral slip w/ inertia ---
        const double latA = std::clamp((v * v / L) * std::sin(Steer),-1100.,1100.);
        Side += (-latA - Side / (brake?.24:.105)) * dt;
        if(v<5.)Side=0.;

        // --- damped body roll / pitch ---
        const double rollT  = -latA * 0.0032;      // right-down on + accel
        const double pitchT = a * 0.0016;          // nose up on accel
        Roll  += (rollT  - Roll)  * std::min(1.0, 8.0 * dt);
        Pitch += (pitchT - Pitch) * std::min(1.0, 8.0 * dt);

        return yaw;
    }
};

