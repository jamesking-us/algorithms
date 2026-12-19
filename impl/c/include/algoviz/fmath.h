// Elementary functions that give the same bits in every language.
//
// The C library's exp, log, sin, cos and tanh may differ in the last digit from other languages
// and platforms, and a single different digit can change which way a randomized algorithm goes.
// These use only +, -, * and /, which IEEE 754 defines exactly, in the same order as the other
// tracer libraries, so they always agree. sqrt, floor, ceil, fabs, fmin and fmax are exact
// everywhere: use the ones in <math.h>. The library and topics are built with -ffp-contract=off so
// that the compiler never fuses a multiply and an add.
#ifndef ALGOVIZ_FMATH_H
#define ALGOVIZ_FMATH_H

#define AV_PI 3.141592653589793

double av_exp(double x);
// Natural logarithm. x must be positive.
double av_log(double x);
double av_sin(double x);
double av_cos(double x);
double av_tanh(double x);
// The logistic function 1 / (1 + e^-x).
double av_sigmoid(double x);

#endif
