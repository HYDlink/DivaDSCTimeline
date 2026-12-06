// 自动生成，请勿手改：tools/gen_opcode_table.py
// 来源：ReDIVA（MIT License, Copyright (c) 2024 korenkonder）
//   src/KKdLib/dsc.cpp dsc_ac_func[]（FT 指令名与参数个数）
//   src/ReDIVA/pv_game/pv_game_pv_data.cpp pv_game_pv_data::dsc_ctrl（参数语义）
// 语义状态：Implemented=执行器有实现；EmptyBranch=执行器为空分支；NotHandled=执行器未处理。

static const ParamInfo kParams_TIME[] = {{0, "time_10us", 1.0f}};
static const ParamInfo kParams_MIKU_MOVE[] = {{0, "rob_id", 1.0f}, {1, "pos_x", 0.001f}, {2, "pos_y", 0.001f}, {3, "pos_z", 0.001f}};
static const ParamInfo kParams_MIKU_ROT[] = {{0, "rob_id", 1.0f}, {1, "rot", 0.001f}};
static const ParamInfo kParams_MIKU_DISP[] = {{0, "rob_id", 1.0f}, {1, "disp", 1.0f}};
static const ParamInfo kParams_MIKU_SHADOW[] = {{0, "rob_id", 1.0f}};
static const ParamInfo kParams_TARGET[] = {{0, "type", 1.0f}, {1, "pos_x", 1.0f}, {2, "pos_y", 1.0f}, {3, "angle", 1.0f}, {4, "distance", 1.0f}, {5, "amplitude", 1.0f}, {6, "frequency", 1.0f}};
static const ParamInfo kParams_SET_MOTION[] = {{0, "rob_id", 1.0f}, {1, "motion_index", 1.0f}, {2, "blend_duration", 0.001f}, {3, "frame_speed", 0.001f}};
static const ParamInfo kParams_SET_PLAYDATA[] = {{0, "rob_id", 1.0f}, {1, "motion_index", 1.0f}};
static const ParamInfo kParams_DATA_CAMERA[] = {{0, "id", 1.0f}, {1, "index", 1.0f}};
static const ParamInfo kParams_CHANGE_FIELD[] = {{0, "field_index", 1.0f}};
static const ParamInfo kParams_EYE_ANIM[] = {{0, "rob_id", 1.0f}, {1, "v114", 1.0f}, {2, "blend_duration", 0.001f}};
static const ParamInfo kParams_MOUTH_ANIM[] = {{0, "rob_id", 1.0f}, {2, "mouth_anim_id", 1.0f}, {3, "blend_duration", 0.001f}, {4, "value", 0.001f}};
static const ParamInfo kParams_HAND_ANIM[] = {{0, "rob_id", 1.0f}, {1, "hand_index", 1.0f}, {2, "hand_anim_id", 1.0f}, {3, "blend_duration", 0.001f}, {4, "value", 0.001f}};
static const ParamInfo kParams_LOOK_ANIM[] = {{0, "rob_id", 1.0f}, {1, "look_anim_id", 1.0f}, {2, "blend_duration", 0.001f}, {3, "value", 0.001f}};
static const ParamInfo kParams_EXPRESSION[] = {{0, "rob_id", 1.0f}, {1, "expression_id", 1.0f}, {2, "blend_duration", 0.001f}, {3, "value", 0.001f}};
static const ParamInfo kParams_LOOK_CAMERA[] = {{0, "rob_id", 1.0f}, {1, "enable", 1.0f}, {2, "blend_duration", 0.001f}, {3, "head_rot_strength", 0.001f}, {4, "eyes_rot_strength", 0.001f}};
static const ParamInfo kParams_LYRIC[] = {{0, "lyric_index", 1.0f}, {1, "color", 1.0f}};
static const ParamInfo kParams_MODE_SELECT[] = {{0, "diff_bits", 1.0f}, {1, "mode", 1.0f}};
static const ParamInfo kParams_EDIT_MOTION[] = {{0, "motion_index", 1.0f}, {1, "frame_speed", 0.001f}, {2, "_blend_type", 1.0f}, {3, "value", 0.001f}};
static const ParamInfo kParams_BAR_TIME_SET[] = {{0, "bpm", 1.0f}, {1, "beats_per_bar_minus_1", 1.0f}};
static const ParamInfo kParams_SHADOWHEIGHT[] = {{0, "rob_id", 1.0f}};
static const ParamInfo kParams_EDIT_FACE[] = {{0, "expression_id", 1.0f}};
static const ParamInfo kParams_MOVE_CAMERA[] = {{0, "duration", 0.001f}, {19, "acceleration_1", 0.001f}, {20, "acceleration_2", 0.001f}};
static const ParamInfo kParams_SHADOWPOS[] = {{0, "rob_id", 1.0f}};
static const ParamInfo kParams_EDIT_LYRIC[] = {{0, "lyric_index", 1.0f}};
static const ParamInfo kParams_EDIT_MOUTH[] = {{0, "mouth_anim_id", 1.0f}};
static const ParamInfo kParams_SET_CHARA[] = {{0, "rob_id", 1.0f}};
static const ParamInfo kParams_EDIT_MOVE[] = {{0, "duration", 1.0f}, {5, "start_rot", 1.0f}, {6, "end_rot", 1.0f}};
static const ParamInfo kParams_EDIT_SHADOW[] = {{0, "enable", 1.0f}};
static const ParamInfo kParams_EDIT_EYELID[] = {{0, "v337", 1.0f}};
static const ParamInfo kParams_EDIT_EYE[] = {{0, "eye_anim_id", 1.0f}, {1, "v533", 0.001f}};
static const ParamInfo kParams_EDIT_ITEM[] = {{0, "index", 1.0f}};
static const ParamInfo kParams_EDIT_EFFECT[] = {{0, "index", 1.0f}, {1, "speed", 0.001f}};
static const ParamInfo kParams_EDIT_DISP[] = {{0, "disp", 1.0f}};
static const ParamInfo kParams_AIM[] = {{0, "rob_id", 1.0f}};
static const ParamInfo kParams_HAND_ITEM[] = {{0, "rob_id", 1.0f}, {1, "hand_index", 1.0f}, {2, "index", 1.0f}};
static const ParamInfo kParams_EDIT_BLUSH[] = {{0, "index", 1.0f}};
static const ParamInfo kParams_NEAR_CLIP[] = {{0, "clip_near", 0.001f}, {1, "pers", 0.001f}};
static const ParamInfo kParams_CLOTH_WET[] = {{0, "rob_id", 1.0f}};
static const ParamInfo kParams_SCENE_FADE[] = {{0, "scene_fade_duration", 0.001f}, {1, "scene_fade_start_alpha", 0.001f}, {2, "scene_fade_end_alpha", 0.001f}, {3, "scene_fade_color0", 0.001f}, {4, "scene_fade_color1", 0.001f}, {5, "scene_fade_color2", 0.001f}};
static const ParamInfo kParams_TONE_TRANS[] = {{0, "start0", 0.001f}, {1, "start1", 0.001f}, {2, "start2", 0.001f}, {3, "end0", 0.001f}, {4, "end1", 0.001f}, {5, "end2", 0.001f}};
static const ParamInfo kParams_SATURATE[] = {{0, "saturate_coef", 0.001f}};
static const ParamInfo kParams_FADE_MODE[] = {{0, "blend_func", 1.0f}};
static const ParamInfo kParams_AUTO_BLINK[] = {{0, "rob_id", 1.0f}};
static const ParamInfo kParams_PARTS_DISP[] = {{0, "rob_id", 1.0f}, {1, "id", 1.0f}, {2, "disp", 1.0f}};
static const ParamInfo kParams_CHARA_SIZE[] = {{0, "rob_id", 1.0f}, {1, "chara_size", 1.0f}};
static const ParamInfo kParams_CHARA_HEIGHT_ADJUST[] = {{0, "rob_id", 1.0f}, {1, "height_adjust", 1.0f}};
static const ParamInfo kParams_ITEM_ANIM[] = {{0, "rob_id", 1.0f}, {1, "index", 1.0f}, {2, "v290", 1.0f}, {3, "disp", 1.0f}};
static const ParamInfo kParams_CHARA_POS_ADJUST[] = {{0, "rob_id", 1.0f}, {1, "pos_x", 0.001f}, {2, "pos_y", 0.001f}, {3, "pos_z", 0.001f}};
static const ParamInfo kParams_SCENE_ROT[] = {{0, "scene_rot", 0.001f}};
static const ParamInfo kParams_EDIT_MOT_SMOOTH_LEN[] = {{0, "rob_id", 1.0f}, {1, "value", 1.0f}};
static const ParamInfo kParams_PV_BRANCH_MODE[] = {{0, "branch_mode", 1.0f}};
static const ParamInfo kParams_DATA_CAMERA_START[] = {{0, "camera_index", 1.0f}, {1, "index", 1.0f}};
static const ParamInfo kParams_MOVIE_PLAY[] = {{0, "play", 1.0f}};
static const ParamInfo kParams_MOVIE_DISP[] = {{0, "state", 1.0f}};
static const ParamInfo kParams_WIND[] = {{0, "rob_id", 1.0f}, {1, "wind_strength_kami", 0.001f}, {2, "wind_strength_outer", 0.001f}};
static const ParamInfo kParams_OSAGE_STEP[] = {{0, "rob_id", 1.0f}, {1, "osage_step_kami", 0.001f}, {2, "osage_step_outer", 0.001f}};
static const ParamInfo kParams_OSAGE_MV_CCL[] = {{0, "rob_id", 1.0f}, {1, "osage_mv_ccl_kami", 0.001f}, {2, "osage_mv_ccl_outer", 0.001f}};
static const ParamInfo kParams_CHARA_COLOR[] = {{0, "rob_id", 1.0f}, {1, "chara_color", 1.0f}};
static const ParamInfo kParams_SE_EFFECT[] = {{0, "index", 1.0f}};
static const ParamInfo kParams_EDIT_MOVE_XYZ[] = {{0, "duration", 1.0f}, {7, "start_rot", 1.0f}, {8, "end_rot", 1.0f}};
static const ParamInfo kParams_EDIT_EYELID_ANIM[] = {{0, "v342", 1.0f}, {1, "blend_duration", 0.001f}, {2, "value", 0.001f}};
static const ParamInfo kParams_EDIT_INSTRUMENT_ITEM[] = {{0, "index", 1.0f}, {1, "frame_speed", 0.001f}};
static const ParamInfo kParams_EDIT_MOTION_LOOP[] = {{0, "motion_index", 1.0f}, {1, "frame_speed", 0.001f}, {2, "_blend_type", 1.0f}, {3, "value", 0.001f}};
static const ParamInfo kParams_EDIT_EXPRESSION[] = {{0, "expression_id", 1.0f}};
static const ParamInfo kParams_EDIT_EYE_ANIM[] = {{0, "eye_anim_id", 1.0f}, {1, "v533", 0.001f}};
static const ParamInfo kParams_EDIT_MOUTH_ANIM[] = {{0, "mouth_anim_id", 1.0f}, {1, "blend_duration", 0.001f}};
static const ParamInfo kParams_EDIT_CAMERA[] = {{0, "duration", 0.001f}, {19, "acceleration_1", 0.001f}, {20, "acceleration_2", 0.001f}};
static const ParamInfo kParams_EDIT_MODE_SELECT[] = {{0, "diff_bits", 1.0f}};
static const ParamInfo kParams_PV_END_FADEOUT[] = {{0, "duration", 0.001f}, {1, "v437", 1.0f}};
static const ParamInfo kParams_ITEM_ANIM_ATTACH[] = {{0, "rob_id", 1.0f}, {1, "index", 1.0f}, {2, "attach", 1.0f}};
static const ParamInfo kParams_SHADOW_RANGE[] = {{0, "shadow_range", 0.001f}};
static const ParamInfo kParams_HAND_SCALE[] = {{0, "rob_id", 1.0f}, {1, "hand", 1.0f}, {2, "scale", 0.001f}};
static const ParamInfo kParams_LIGHT_POS[] = {{0, "pos_x", 0.001f}, {1, "pos_y", 0.001f}, {2, "pos_z", 0.001f}, {3, "index", 1.0f}};
static const ParamInfo kParams_SHADOW_CAST[] = {{0, "rob_id", 1.0f}, {1, "shadow_cast", 1.0f}};
static const ParamInfo kParams_EDIT_MOTION_F[] = {{0, "motion_index", 1.0f}, {1, "frame_speed", 0.001f}, {2, "_blend_type", 1.0f}, {3, "value", 0.001f}};
static const ParamInfo kParams_BLOOM[] = {{0, "id", 1.0f}, {1, "duration", 1.0f}};
static const ParamInfo kParams_COLOR_COLLE[] = {{0, "set", 1.0f}, {1, "id", 1.0f}, {2, "duration", 1.0f}};
static const ParamInfo kParams_DOF[] = {{0, "set", 1.0f}, {1, "id", 1.0f}, {2, "duration", 1.0f}};
static const ParamInfo kParams_CHARA_ALPHA[] = {{0, "rob_id", 1.0f}, {1, "alpha", 0.001f}, {2, "duration", 1.0f}, {3, "type", 1.0f}};
static const ParamInfo kParams_AOTO_CAP[] = {{0, "enable", 1.0f}};
static const ParamInfo kParams_MAN_CAP[] = {{0, "slot", 1.0f}};
static const ParamInfo kParams_TOON[] = {{0, "npr_param", 1.0f}, {1, "value", 1.0f}};
static const ParamInfo kParams_ITEM_ALPHA[] = {{0, "rob_id", 1.0f}, {1, "alpha", 0.001f}, {2, "duration", 1.0f}, {3, "type", 1.0f}};
static const ParamInfo kParams_MOVIE_CUT_CHG[] = {{0, "index", 1.0f}};
static const ParamInfo kParams_CHARA_LIGHT[] = {{0, "id", 1.0f}, {1, "transition", 1.0f}};
static const ParamInfo kParams_STAGE_LIGHT[] = {{0, "id", 1.0f}, {1, "transition", 1.0f}};
static const ParamInfo kParams_AGEAGE_CTRL[] = {{0, "rob_id", 1.0f}, {1, "parts", 1.0f}, {2, "npr", 1.0f}, {3, "speed", 1.0f}, {4, "skip", 1.0f}, {5, "disp", 1.0f}};

static const OpcodeInfo kFtOpcodes[kFtOpcodeCount] = {
    {0, 0, 0, "END", SemanticStatus::Implemented, false, nullptr, 0},
    {1, 1, 1, "TIME", SemanticStatus::Implemented, false, kParams_TIME, 1},
    {2, 3, 4, "MIKU_MOVE", SemanticStatus::Implemented, true, kParams_MIKU_MOVE, 4},
    {3, 1, 2, "MIKU_ROT", SemanticStatus::Implemented, true, kParams_MIKU_ROT, 2},
    {4, 1, 2, "MIKU_DISP", SemanticStatus::Implemented, true, kParams_MIKU_DISP, 2},
    {5, 1, 2, "MIKU_SHADOW", SemanticStatus::Implemented, true, kParams_MIKU_SHADOW, 1},
    {6, 7, 7, "TARGET", SemanticStatus::Implemented, false, kParams_TARGET, 7},
    {7, 3, 4, "SET_MOTION", SemanticStatus::Implemented, true, kParams_SET_MOTION, 4},
    {8, 1, 2, "SET_PLAYDATA", SemanticStatus::Implemented, true, kParams_SET_PLAYDATA, 2},
    {9, 5, 6, "EFFECT", SemanticStatus::EmptyBranch, false, nullptr, 0},
    {10, 2, 2, "FADEIN_FIELD", SemanticStatus::EmptyBranch, false, nullptr, 0},
    {11, 1, 1, "EFFECT_OFF", SemanticStatus::EmptyBranch, false, nullptr, 0},
    {12, 6, 6, "SET_CAMERA", SemanticStatus::EmptyBranch, false, nullptr, 0},
    {13, 2, 2, "DATA_CAMERA", SemanticStatus::Implemented, false, kParams_DATA_CAMERA, 2},
    {14, 1, 1, "CHANGE_FIELD", SemanticStatus::Implemented, false, kParams_CHANGE_FIELD, 1},
    {15, 1, 1, "HIDE_FIELD", SemanticStatus::EmptyBranch, false, nullptr, 0},
    {16, 3, 3, "MOVE_FIELD", SemanticStatus::EmptyBranch, false, nullptr, 0},
    {17, 2, 2, "FADEOUT_FIELD", SemanticStatus::EmptyBranch, false, nullptr, 0},
    {18, 2, 3, "EYE_ANIM", SemanticStatus::Implemented, true, kParams_EYE_ANIM, 3},
    {19, 3, 5, "MOUTH_ANIM", SemanticStatus::Implemented, true, kParams_MOUTH_ANIM, 4},
    {20, 4, 5, "HAND_ANIM", SemanticStatus::Implemented, true, kParams_HAND_ANIM, 5},
    {21, 3, 4, "LOOK_ANIM", SemanticStatus::Implemented, true, kParams_LOOK_ANIM, 4},
    {22, 3, 4, "EXPRESSION", SemanticStatus::Implemented, true, kParams_EXPRESSION, 4},
    {23, 4, 5, "LOOK_CAMERA", SemanticStatus::Implemented, true, kParams_LOOK_CAMERA, 5},
    {24, 1, 2, "LYRIC", SemanticStatus::Implemented, false, kParams_LYRIC, 2},
    {25, 0, 0, "MUSIC_PLAY", SemanticStatus::Implemented, false, nullptr, 0},
    {26, 1, 2, "MODE_SELECT", SemanticStatus::Implemented, false, kParams_MODE_SELECT, 2},
    {27, 2, 4, "EDIT_MOTION", SemanticStatus::Implemented, false, kParams_EDIT_MOTION, 4},
    {28, 2, 2, "BAR_TIME_SET", SemanticStatus::Implemented, false, kParams_BAR_TIME_SET, 2},
    {29, 1, 2, "SHADOWHEIGHT", SemanticStatus::Implemented, true, kParams_SHADOWHEIGHT, 1},
    {30, 2, 1, "EDIT_FACE", SemanticStatus::Implemented, false, kParams_EDIT_FACE, 1},
    {31, 19, 21, "MOVE_CAMERA", SemanticStatus::Implemented, false, kParams_MOVE_CAMERA, 3},
    {32, 0, 0, "PV_END", SemanticStatus::Implemented, false, nullptr, 0},
    {33, 2, 3, "SHADOWPOS", SemanticStatus::Implemented, true, kParams_SHADOWPOS, 1},
    {34, 2, 2, "EDIT_LYRIC", SemanticStatus::Implemented, false, kParams_EDIT_LYRIC, 1},
    {35, 5, 5, "EDIT_TARGET", SemanticStatus::EmptyBranch, false, nullptr, 0},
    {36, 1, 1, "EDIT_MOUTH", SemanticStatus::Implemented, false, kParams_EDIT_MOUTH, 1},
    {37, 1, 1, "SET_CHARA", SemanticStatus::Implemented, true, kParams_SET_CHARA, 1},
    {38, 7, 7, "EDIT_MOVE", SemanticStatus::Implemented, false, kParams_EDIT_MOVE, 3},
    {39, 1, 1, "EDIT_SHADOW", SemanticStatus::Implemented, false, kParams_EDIT_SHADOW, 1},
    {40, 1, 1, "EDIT_EYELID", SemanticStatus::Implemented, false, kParams_EDIT_EYELID, 1},
    {41, 2, 2, "EDIT_EYE", SemanticStatus::Implemented, false, kParams_EDIT_EYE, 2},
    {42, 1, 1, "EDIT_ITEM", SemanticStatus::Implemented, false, kParams_EDIT_ITEM, 1},
    {43, 2, 2, "EDIT_EFFECT", SemanticStatus::Implemented, false, kParams_EDIT_EFFECT, 2},
    {44, 1, 1, "EDIT_DISP", SemanticStatus::Implemented, false, kParams_EDIT_DISP, 1},
    {45, 2, 2, "EDIT_HAND_ANIM", SemanticStatus::EmptyBranch, false, nullptr, 0},
    {46, 3, 3, "AIM", SemanticStatus::Implemented, true, kParams_AIM, 1},
    {47, 3, 3, "HAND_ITEM", SemanticStatus::Implemented, true, kParams_HAND_ITEM, 3},
    {48, 1, 1, "EDIT_BLUSH", SemanticStatus::Implemented, false, kParams_EDIT_BLUSH, 1},
    {49, 2, 2, "NEAR_CLIP", SemanticStatus::Implemented, false, kParams_NEAR_CLIP, 2},
    {50, 1, 2, "CLOTH_WET", SemanticStatus::Implemented, true, kParams_CLOTH_WET, 1},
    {51, 3, 3, "LIGHT_ROT", SemanticStatus::EmptyBranch, false, nullptr, 0},
    {52, 6, 6, "SCENE_FADE", SemanticStatus::Implemented, false, kParams_SCENE_FADE, 6},
    {53, 6, 6, "TONE_TRANS", SemanticStatus::Implemented, false, kParams_TONE_TRANS, 6},
    {54, 1, 1, "SATURATE", SemanticStatus::Implemented, false, kParams_SATURATE, 1},
    {55, 1, 1, "FADE_MODE", SemanticStatus::Implemented, false, kParams_FADE_MODE, 1},
    {56, 2, 2, "AUTO_BLINK", SemanticStatus::Implemented, true, kParams_AUTO_BLINK, 1},
    {57, 3, 3, "PARTS_DISP", SemanticStatus::Implemented, true, kParams_PARTS_DISP, 3},
    {58, 1, 1, "TARGET_FLYING_TIME", SemanticStatus::Implemented, false, nullptr, 0},
    {59, 2, 2, "CHARA_SIZE", SemanticStatus::Implemented, true, kParams_CHARA_SIZE, 2},
    {60, 2, 2, "CHARA_HEIGHT_ADJUST", SemanticStatus::Implemented, true, kParams_CHARA_HEIGHT_ADJUST, 2},
    {61, 4, 4, "ITEM_ANIM", SemanticStatus::Implemented, true, kParams_ITEM_ANIM, 4},
    {62, 4, 4, "CHARA_POS_ADJUST", SemanticStatus::Implemented, true, kParams_CHARA_POS_ADJUST, 4},
    {63, 1, 1, "SCENE_ROT", SemanticStatus::Implemented, false, kParams_SCENE_ROT, 1},
    {64, 2, 2, "EDIT_MOT_SMOOTH_LEN", SemanticStatus::Implemented, true, kParams_EDIT_MOT_SMOOTH_LEN, 2},
    {65, 1, 1, "PV_BRANCH_MODE", SemanticStatus::Implemented, false, kParams_PV_BRANCH_MODE, 1},
    {66, 2, 2, "DATA_CAMERA_START", SemanticStatus::Implemented, false, kParams_DATA_CAMERA_START, 2},
    {67, 1, 1, "MOVIE_PLAY", SemanticStatus::Implemented, false, kParams_MOVIE_PLAY, 1},
    {68, 1, 1, "MOVIE_DISP", SemanticStatus::Implemented, false, kParams_MOVIE_DISP, 1},
    {69, 3, 3, "WIND", SemanticStatus::Implemented, true, kParams_WIND, 3},
    {70, 3, 3, "OSAGE_STEP", SemanticStatus::Implemented, true, kParams_OSAGE_STEP, 3},
    {71, 3, 3, "OSAGE_MV_CCL", SemanticStatus::Implemented, true, kParams_OSAGE_MV_CCL, 3},
    {72, 2, 2, "CHARA_COLOR", SemanticStatus::Implemented, true, kParams_CHARA_COLOR, 2},
    {73, 1, 1, "SE_EFFECT", SemanticStatus::Implemented, false, kParams_SE_EFFECT, 1},
    {74, 9, 9, "EDIT_MOVE_XYZ", SemanticStatus::Implemented, false, kParams_EDIT_MOVE_XYZ, 3},
    {75, 3, 3, "EDIT_EYELID_ANIM", SemanticStatus::Implemented, false, kParams_EDIT_EYELID_ANIM, 3},
    {76, 2, 2, "EDIT_INSTRUMENT_ITEM", SemanticStatus::Implemented, false, kParams_EDIT_INSTRUMENT_ITEM, 2},
    {77, 4, 4, "EDIT_MOTION_LOOP", SemanticStatus::Implemented, false, kParams_EDIT_MOTION_LOOP, 4},
    {78, 2, 2, "EDIT_EXPRESSION", SemanticStatus::Implemented, false, kParams_EDIT_EXPRESSION, 1},
    {79, 3, 3, "EDIT_EYE_ANIM", SemanticStatus::Implemented, false, kParams_EDIT_EYE_ANIM, 2},
    {80, 2, 2, "EDIT_MOUTH_ANIM", SemanticStatus::Implemented, false, kParams_EDIT_MOUTH_ANIM, 2},
    {81, 24, 24, "EDIT_CAMERA", SemanticStatus::Implemented, false, kParams_EDIT_CAMERA, 3},
    {82, 1, 1, "EDIT_MODE_SELECT", SemanticStatus::Implemented, false, kParams_EDIT_MODE_SELECT, 1},
    {83, 2, 2, "PV_END_FADEOUT", SemanticStatus::Implemented, false, kParams_PV_END_FADEOUT, 2},
    {84, 1, 1, "TARGET_FLAG", SemanticStatus::EmptyBranch, false, nullptr, 0},
    {85, 3, 3, "ITEM_ANIM_ATTACH", SemanticStatus::Implemented, true, kParams_ITEM_ANIM_ATTACH, 3},
    {86, 1, 1, "SHADOW_RANGE", SemanticStatus::Implemented, false, kParams_SHADOW_RANGE, 1},
    {87, 3, 3, "HAND_SCALE", SemanticStatus::Implemented, true, kParams_HAND_SCALE, 3},
    {88, 4, 4, "LIGHT_POS", SemanticStatus::Implemented, false, kParams_LIGHT_POS, 4},
    {89, 1, 1, "FACE_TYPE", SemanticStatus::EmptyBranch, false, nullptr, 0},
    {90, 2, 2, "SHADOW_CAST", SemanticStatus::Implemented, true, kParams_SHADOW_CAST, 2},
    {91, 6, 6, "EDIT_MOTION_F", SemanticStatus::Implemented, false, kParams_EDIT_MOTION_F, 4},
    {92, 3, 3, "FOG", SemanticStatus::EmptyBranch, false, nullptr, 0},
    {93, 2, 2, "BLOOM", SemanticStatus::Implemented, false, kParams_BLOOM, 2},
    {94, 3, 3, "COLOR_COLLE", SemanticStatus::Implemented, false, kParams_COLOR_COLLE, 3},
    {95, 3, 3, "DOF", SemanticStatus::Implemented, false, kParams_DOF, 3},
    {96, 4, 4, "CHARA_ALPHA", SemanticStatus::Implemented, true, kParams_CHARA_ALPHA, 4},
    {97, 1, 1, "AOTO_CAP", SemanticStatus::Implemented, false, kParams_AOTO_CAP, 1},
    {98, 1, 1, "MAN_CAP", SemanticStatus::Implemented, false, kParams_MAN_CAP, 1},
    {99, 3, 3, "TOON", SemanticStatus::Implemented, false, kParams_TOON, 2},
    {100, 3, 3, "SHIMMER", SemanticStatus::EmptyBranch, false, nullptr, 0},
    {101, 4, 4, "ITEM_ALPHA", SemanticStatus::Implemented, true, kParams_ITEM_ALPHA, 4},
    {102, 1, 1, "MOVIE_CUT_CHG", SemanticStatus::Implemented, false, kParams_MOVIE_CUT_CHG, 1},
    {103, 3, 3, "CHARA_LIGHT", SemanticStatus::Implemented, false, kParams_CHARA_LIGHT, 2},
    {104, 3, 3, "STAGE_LIGHT", SemanticStatus::Implemented, false, kParams_STAGE_LIGHT, 2},
    {105, 8, 8, "AGEAGE_CTRL", SemanticStatus::Implemented, false, kParams_AGEAGE_CTRL, 6},
    {106, 2, 2, "PSE", SemanticStatus::NotHandled, false, nullptr, 0},
};
