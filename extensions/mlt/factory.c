// SPDX-License-Identifier: GPL-3.0-or-later
#include <framework/mlt.h>
void *speedzoom_transition_create(mlt_profile, mlt_service_type, const char *, const void *);
MLT_REPOSITORY
{
    MLT_REGISTER(mlt_service_transition_type, "speedzoom_transition", speedzoom_transition_create);
}
