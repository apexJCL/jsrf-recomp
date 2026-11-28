/*
 * orbit_cam.h - the orbit_cam mod (orbit_cam.c, openspec change
 * jsrf-orbit-cam): the right stick turns and tilts the chase camera, and
 * first person moves to a button.
 *
 * Without the enhancements layer, or with a toolkit before mod API v4,
 * orbit_cam_mod returns NULL and main.c leaves it out of the table, and the
 * player helpers do nothing.
 */
#ifndef JSRF_ORBIT_CAM_H
#define JSRF_ORBIT_CAM_H

#include <stdint.h>

const void *orbit_cam_mod(void);

/* The stick pre hid from one exec, for its post. It lives in the wrapper's
 * frame, not in the mod: the exec can run another CPlayer's exec inside it
 * (the ICALL at 0x80AF6), whose pair would overwrite a shared copy. */
struct orbit_cam_hid {
    uint32_t state, x, y;
};

/* Around the CPlayer exec (sub_00080340, ecx player), from its wrapper in
 * recomp_manual.c: pre returns non-zero when post must run after the exec,
 * with the same hid. */
int orbit_cam_player_pre(uint32_t player, struct orbit_cam_hid *hid);
void orbit_cam_player_post(uint32_t player, const struct orbit_cam_hid *hid);

#endif /* JSRF_ORBIT_CAM_H */
