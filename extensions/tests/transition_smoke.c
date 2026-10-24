/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <framework/mlt.h>
#include <stdio.h>
static void check(mlt_transition transition, mlt_position position, int use_b)
{
    mlt_frame a = mlt_frame_init(NULL);
    mlt_frame b = mlt_frame_init(NULL);
    assert(a && b);
    mlt_frame_set_position(a, position);
    mlt_frame_set_position(b, position);
    assert(mlt_transition_process(transition, a, b) == (use_b ? b : a));
    mlt_frame_close(b);
    mlt_frame_close(a);
}
int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;
    if (!mlt_factory_init(argv[1]))
        return 3;
    mlt_profile profile = mlt_profile_init("atsc_1080p_25");
    assert(profile);
    mlt_transition transition = mlt_factory_transition(profile, "speedzoom_transition", NULL);
    if (!transition)
        return 4;
    mlt_properties props = MLT_TRANSITION_PROPERTIES(transition);
    assert(mlt_properties_get_int(props, "_transition_type") == 1);
    assert(mlt_properties_get_int(props, "speedzoom_version") == 2);
    assert(mlt_properties_get_double(props, "switch_point") == 0.5);
    mlt_transition_set_in_and_out(transition, 100, 124);
    for (int n = 100; n <= 124; ++n)
        check(transition, n, n >= 112);
    mlt_properties_set_double(props, "switch_point", 0.2);
    for (int n = 100; n <= 124; ++n)
        check(transition, n, n >= 105);
    mlt_properties_set_double(props, "switch_point", 1.0);
    for (int n = 100; n <= 124; ++n)
        check(transition, n, n >= 123);
    mlt_transition_set_in_and_out(transition, 0, 1);
    check(transition, 0, 0);
    check(transition, 1, 1);
    mlt_transition_set_in_and_out(transition, 0, 0);
    check(transition, 0, 1);
    mlt_transition_close(transition);
    mlt_profile_close(profile);
    mlt_factory_close();
    puts("PASS: MLT transition registration and A/B selection");
    return 0;
}
