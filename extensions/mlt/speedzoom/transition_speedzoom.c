/* P0: native video-only transition with adjustable A/B switch.
 * MLT's transition_get_frame supports returning either borrowed input frame and
 * hides only that transition type on the other track. Do not close either frame:
 * the upstream service/tractor owns them. No image/audio buffer is allocated or
 * mutated here. Actual tractor renders (including independent mix audio) are
 * covered by tests/render_transition.py; pointer-only tests are insufficient.
 */
#include "speedzoom_timing.h"
#include <framework/mlt.h>
static mlt_frame process(mlt_transition transition, mlt_frame a_frame, mlt_frame b_frame)
{
    mlt_properties properties = MLT_TRANSITION_PROPERTIES(transition);
    const int64_t position = mlt_frame_get_position(a_frame);
    const int64_t in = mlt_transition_get_in(transition);
    const int64_t out = mlt_transition_get_out(transition);
    const double point = mlt_properties_get_double(properties, "switch_point");
    return speedzoom_use_b_frame(position, in, out, point) ? b_frame : a_frame;
}
void *speedzoom_transition_create(mlt_profile profile,
                                  mlt_service_type type,
                                  const char *id,
                                  const void *arg)
{
    (void) profile;
    (void) type;
    (void) id;
    (void) arg;
    mlt_transition transition = mlt_transition_new();
    if (!transition)
        return NULL;
    transition->process = process;
    mlt_properties properties = MLT_TRANSITION_PROPERTIES(transition);
    mlt_properties_set_int(properties, "_transition_type", 1);
    mlt_properties_set_double(properties, "switch_point", 0.5);
    mlt_properties_set_int(properties, "speedzoom_version", 1);
    return transition;
}
