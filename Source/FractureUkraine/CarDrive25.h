#pragma once
#include <cmath>
#include <algorithm>


// Four unilateral spring/damper contacts. Positions in cm, time in s, slopes in radians.
// Each corner carries a quarter of the static load. Moments use radii of gyration.
struct FCarRide {
    double Z=0, V=0, Pitch=0, Roll=0, PitchRate=0, RollRate=0;
    double Grip=1;
    bool Ready=false;
    void Step(double dt,double fl,double fr,double rl,double rr,double ax,double ay,bool heavy){
        const double floor[4]={fl,fr,rl,rr};
        const double mean=(fl+fr+rl+rr)*.25;
        if(!Ready){Z=mean;Ready=true;}
        const double k=heavy?82.:112., c=heavy?10.:12.5;
        const double cg=heavy?85.:54.;
        for(double remaining=std::min(dt,.1);remaining>0;remaining-=1./120.){
            const double h=std::min(remaining,1./120.);
            double lift=0, nose=0, bank=0;
            for(int i=0;i<4;++i){
                const double x=i<2?142.:-142., y=(i%2)?82.:-82.;
                const double deflection=floor[i]-Z-x*Pitch+y*Roll;
                const double rate=V+x*PitchRate-y*RollRate;
                const double force=deflection < -18.?0.:std::clamp(981.+k*deflection-c*rate+
                    360.*std::max(0.,deflection-10.),0.,5200.)*.25;
                lift+=force;nose+=x*force;bank-=y*force;
            }
            Grip=std::clamp(lift/981.,0.,1.);
            V+=(lift-981.)*h;
            PitchRate+=(nose+cg*ax*Grip)*h/16500.;
            RollRate+=(bank-cg*ay*Grip)*h/6300.;
            Z+=V*h;
            Pitch=std::clamp(Pitch+PitchRate*h,-.31,.31);
            Roll=std::clamp(Roll+RollRate*h,-.31,.31);
        }
    }
};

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

