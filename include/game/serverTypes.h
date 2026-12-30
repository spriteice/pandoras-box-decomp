#ifndef GAME_SERVERTYPES_H
#define GAME_SERVERTYPES_H

// The type of each server, which its items have too. func_0017D0A0 adds the
// servers and names them. These names follow the ones it uses.
const unsigned int CONTEXT_SERVER_TYPE = 1;         // "GOServer"
const unsigned int PRIM_MASTER_SERVER_TYPE = 2;     // parent of the strip servers
const unsigned int ANIM_SERVER_TYPE = 3;
const unsigned int SCRIPT_SERVER_TYPE = 4;
const unsigned int MASTER_SERVER_TYPE = 5;          // parent of most servers
const unsigned int LIGHT_SERVER_TYPE = 6;
const unsigned int TEXTURE_SERVER_TYPE = 7;
const unsigned int MATERIAL_SERVER_TYPE = 8;
const unsigned int CAMERA_SERVER_TYPE = 9;
const unsigned int PRO_SERVER_TYPE = 10;            // "ProServer"
const unsigned int EPI_SERVER_TYPE = 11;            // "EpiServer"
const unsigned int CLUT_SERVER_TYPE = 12;
const unsigned int RENDER_MASTER_SERVER_TYPE = 13;  // parent of the render servers
const unsigned int TRI_STRIP_SERVER_TYPE = 14;
const unsigned int MODEL_SERVER_TYPE = 15;
const unsigned int COLLISION_SERVER_TYPE = 17;
const unsigned int PARTICLE_SERVER_TYPE = 19;
const unsigned int WAYPOINT_SERVER_TYPE = 20;
const unsigned int EVENT_SERVER_TYPE = 21;
const unsigned int BEHAVIOR_SERVER_TYPE = 23;
const unsigned int SOUND_SERVER_TYPE = 24;
const unsigned int EMITTER_SERVER_TYPE = 26;
const unsigned int WAD_SERVER_TYPE = 27;
const unsigned int PRIM_SERVER_TYPE = 28;           // "renEEPrimSvr"
const unsigned int SKINNED_STRIP_SERVER_TYPE = 29;  // "renSTriStripSvr", a guess
const unsigned int EFFECTS_SERVER_TYPE = 30;
const unsigned int PARTICLE_PRIM_SERVER_TYPE = 32;
const unsigned int FLASH_SERVER_TYPE = 33;
const unsigned int FLASH_PRIM_SERVER_TYPE = 34;
const unsigned int LINE_SERVER_TYPE = 35;
const unsigned int LINE_STRIP_SERVER_TYPE = 36;
const unsigned int SHADOW_SERVER_TYPE = 39;

#endif
