#ifndef SPEEDZOOM_TIMING_H
#define SPEEDZOOM_TIMING_H
#include <math.h>
#include <stdint.h>
static inline double speedzoom_normalize_switch_point(double value)
{
    if (!isfinite(value))
        return 0.5;
    if (value < 0.0)
        return 0.0;
    if (value > 1.0)
        return 1.0;
    return value;
}
static inline int speedzoom_use_b_frame(int64_t position,
                                        int64_t in,
                                        int64_t out,
                                        double switch_point)
{
    if (out < in)
        return position >= in;
    const int64_t count = out - in + 1;
    if (count <= 1)
        return 1;
    if (count == 2)
        return position >= out;
    const double point = speedzoom_normalize_switch_point(switch_point);
    int64_t switch_frame = (int64_t) floor(point * (double) (count - 1) + 0.5);
    if (switch_frame < 1)
        switch_frame = 1;
    if (switch_frame > count - 2)
        switch_frame = count - 2;
    return (position - in) >= switch_frame;
}
#endif
