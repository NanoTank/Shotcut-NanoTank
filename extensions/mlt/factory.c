// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 NanoTank.
#include <framework/mlt.h>
void *speedzoom_transition_create(mlt_profile, mlt_service_type, const char *, const void *);
void *nanotank_scrolltext_create(mlt_profile, mlt_service_type, const char *, const void *);
void *fade_through_white_create(mlt_profile, mlt_service_type, const char *, const void *);
void *camera_flash_create(mlt_profile, mlt_service_type, const char *, const void *);
MLT_REPOSITORY
{
    MLT_REGISTER(mlt_service_filter_type, "nanotank_camera_flash", camera_flash_create);
    MLT_REGISTER(mlt_service_transition_type, "speedzoom_transition", speedzoom_transition_create);
    MLT_REGISTER(mlt_service_transition_type, "fade_through_white", fade_through_white_create);
    MLT_REGISTER(mlt_service_producer_type, "nanotank_scrolltext", nanotank_scrolltext_create);
}
