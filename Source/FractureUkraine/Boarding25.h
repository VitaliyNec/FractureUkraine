#pragma once

namespace Boarding25 {
inline constexpr double TankRadius=485.;
inline constexpr double CarRadius=520.;

constexpr bool TankAvailable(double Distance,bool Intact)
{
    return Intact&&Distance<=TankRadius;
}
constexpr bool PreferCar(double TankDistance,double CarDistance,bool TankIntact)
{
    return CarDistance<=CarRadius&&(!TankAvailable(TankDistance,TankIntact)||CarDistance<=TankDistance);
}
static_assert(!PreferCar(300.,400.,true));
static_assert(PreferCar(400.,300.,true));
static_assert(PreferCar(500.,350.,true));
static_assert(PreferCar(300.,400.,false));
static_assert(PreferCar(400.,400.,true));
static_assert(!PreferCar(485.,520.,true));
static_assert(PreferCar(485.,485.,true));
static_assert(PreferCar(485.01,520.,true));
static_assert(!PreferCar(600.,520.01,true));
}
