#include <cmath>
#include <fstream>
#include <string>

#include "engine/core/log.h"
#include "game/game.h"
#include "game/lua_entity.h"
#include "game/script_host.h"

namespace pt::game {
namespace {

constexpr const char* kGameKey = "pt.Game";

Game& G(lua_State* L) {
    lua_getfield(L, LUA_REGISTRYINDEX, kGameKey);
    auto* game = static_cast<Game*>(lua_touserdata(L, -1));
    lua_pop(L, 1);
    return *game;
}

std::string Str(lua_State* L, int index) {
    size_t length = 0;
    const char* text = lua_tolstring(L, index, &length);
    return text ? std::string(text, length) : std::string();
}

int FoxLog(lua_State* L) {
    std::string text;
    for (int i = 1; i <= lua_gettop(L); ++i) {
        text += LuaVm::ToString(L, i);
    }
    LogDebug("lua: {}", text);
    return 0;
}

int FloorIsCurrentFloorName(lua_State* L) {
    lua_pushboolean(L, G(L).Floor().IsCurrentFloorName(Str(L, 1)));
    return 1;
}

int FloorGetLoopCount(lua_State* L) {
    lua_pushnumber(L, G(L).Floor().LoopCount());
    return 1;
}

int FloorSetFloorLevel(lua_State* L) {
    G(L).Floor().SetFloorLevel(Str(L, 1));
    return 0;
}

int FloorSubFloorLevel(lua_State* L) {
    G(L).Floor().SubFloorLevel();
    return 0;
}

int FloorAddFloorLevel(lua_State* L) {
    G(L).Floor().AddFloorLevel();
    return 0;
}

int FloorGetFloorLevel(lua_State* L) {
    lua_pushnumber(L, G(L).Floor().Index());
    return 1;
}

int FloorSetFloorLevelAndName(lua_State* L) {
    G(L).Floor().SetFloorLevelAndName(static_cast<int>(luaL_checknumber(L, 1)), Str(L, 2));
    return 0;
}

int FloorRelocateGimmicks(lua_State* L) {
    lua_pushnumber(L, 0);
    return 1;
}

int FloorStartNazoTrueEnd(lua_State* L) {
    G(L).Nazo().Activate(NazoId::TrueEnd);
    return 0;
}

int FloorGoNextFloor(lua_State* L) {
    G(L).Floor().GoNextFloor();
    return 0;
}

int SystemSoundPostEvent(lua_State* L) {
    glm::vec3 position(0.0f);
    const bool positional = ReadVector3(L, 2, position);
    G(L).PostSound(Str(L, 1), position, positional);
    return 0;
}

int SystemSoundPostEvent2D(lua_State* L) {
    G(L).PostSound(Str(L, 1), glm::vec3(0.0f), false);
    return 0;
}

int SoundRegisterAnimEvent(lua_State* L) {
    G(L).RegisterAnimEvent(Str(L, 1), Str(L, 2));
    return 0;
}

int SystemCallBGM(lua_State* L) {
    G(L).CallBgm(Str(L, 1));
    return 0;
}

int SystemStopBGM(lua_State* L) {
    G(L).StopBgm(Str(L, 1));
    return 0;
}

int SystemIsPlayingBGM(lua_State* L) {
    lua_pushboolean(L, G(L).IsPlayingBgm(Str(L, 1)));
    return 1;
}

int SystemPadEnable(lua_State* L) {
    G(L).Controller().SetPadEnablePending(lua_toboolean(L, 1) != 0);
    return 0;
}

int ObjectGetGameObjectId(lua_State* L) {
    lua_pushnumber(L, G(L).Objects().GetId(Str(L, 1), Str(L, 2)));
    return 1;
}

int ObjectSendCommand(lua_State* L) {
    const uint32_t id = static_cast<uint32_t>(luaL_checknumber(L, 1));
    if (!lua_istable(L, 2)) {
        return 0;
    }
    GameCommand command;
    lua_pushnil(L);
    while (lua_next(L, 2) != 0) {
        if (lua_type(L, -2) == LUA_TSTRING) {
            const std::string key = Str(L, -2);
            if (lua_isboolean(L, -1)) {
                command.args[key] = lua_toboolean(L, -1) != 0;
            } else if (lua_type(L, -1) == LUA_TNUMBER) {
                command.args[key] = lua_tonumber(L, -1);
            } else if (lua_type(L, -1) == LUA_TSTRING) {
                command.args[key] = Str(L, -1);
            }
        }
        lua_pop(L, 1);
    }
    if (auto id_value = command.String("id")) {
        command.id = *id_value;
        command.args.erase("id");
    }
    G(L).Objects().SendCommand(id, command);
    return 0;
}

int MainLoadStage(lua_State* L) {
    G(L).Stages().RequestLoad(Str(L, 1), Str(L, 2), Str(L, 3), Str(L, 4), Str(L, 5));
    return 0;
}

int MainChangeStageId(lua_State* L) {
    G(L).Stages().ChangeStageId(Str(L, 1), Str(L, 2));
    return 0;
}

int MainActivateStage(lua_State* L) {
    if (G(L).NightDoorPending() && Str(L, 1) == "next") {
        LogInfo("loop browser: the night's start room keeps the hallway down");
        return 0;
    }
    G(L).Stages().RequestActivate(Str(L, 1));
    return 0;
}

int MainDeactivateStage(lua_State* L) {
    G(L).Stages().DeactivateStage(Str(L, 1));
    return 0;
}

int MainUnloadStage(lua_State* L) {
    G(L).Stages().RequestUnload(Str(L, 1));
    return 0;
}

int MainSetNextStageByPath(lua_State* L) {
    G(L).Stages().RequestLocation(Str(L, 1));
    return 0;
}

int MainUnloadStageAll(lua_State* L) {
    G(L).Stages().UnloadAll();
    return 0;
}

int MainIsGuiEditor(lua_State* L) {
    lua_pushboolean(L, 0);
    return 1;
}

int ControllerChangeGameStep(lua_State* L) {
    G(L).Controller().ChangeGameStep(Str(L, 1));
    return 0;
}

int ControllerSendMessage(lua_State* L) {
    G(L).SendControllerMessage(Str(L, 1));
    return 0;
}

int ControllerVisibleControlSubtitle(lua_State* L) {
    G(L).SetSubtitleVisible(Str(L, 1), lua_toboolean(L, 2) != 0);
    return 0;
}

int ControllerStartFullScreenBlur(lua_State* L) {
    G(L).Effects().full_screen_blur = true;
    return 0;
}

int ControllerStopFullScreenBlur(lua_State* L) {
    G(L).Effects().full_screen_blur = false;
    return 0;
}

int ControllerFinishEndingRestartGame(lua_State* L) {
    G(L).Controller().FinishEnding();
    return 0;
}

int ControllerDisableOption(lua_State* L) {
    G(L).Controller().DisableOption();
    return 0;
}

int ControllerGotoGameOver(lua_State* L) {
    G(L).Controller().SetStep(16);
    return 0;
}

int ControllerGotoEnding(lua_State* L) {
    G(L).Controller().SetStep(21);
    return 0;
}

int ControllerResetGame(lua_State* L) {
    G(L).Controller().SetStep(17);
    return 0;
}

int ControllerSaveGame(lua_State* L) {
    G(L).Controller().SaveGame();
    return 0;
}

int FadeSetFadeColor(lua_State* L) {
    G(L).Effects().SetFadeColor(static_cast<int>(luaL_optnumber(L, 1, 0)), static_cast<int>(luaL_optnumber(L, 2, 0)),
                                static_cast<int>(luaL_optnumber(L, 3, 0)), static_cast<int>(luaL_optnumber(L, 4, 255)));
    return 0;
}

int FadeCallFadeOut(lua_State* L) {
    ScreenEffects& fx = G(L).Effects();
    fx.CallFadeOut(static_cast<float>(luaL_optnumber(L, 1, fx.fade_default_time)));
    return 0;
}

int FadeCallFadeIn(lua_State* L) {
    ScreenEffects& fx = G(L).Effects();
    fx.CallFadeIn(static_cast<float>(luaL_optnumber(L, 1, fx.fade_default_time)));
    return 0;
}

int FadeCustomSetting(lua_State* L) {
    G(L).Effects().FadeCustomSetting(static_cast<int>(luaL_optnumber(L, 1, 0)), static_cast<int>(luaL_optnumber(L, 2, 0)));
    return 0;
}

int FadeCallStrongFadeOut(lua_State* L) {
    ScreenEffects& fx = G(L).Effects();
    fx.CallStrongFadeOut(static_cast<float>(luaL_optnumber(L, 1, fx.fade_default_time)));
    return 0;
}

int FadeSetFadeTime(lua_State* L) {
    G(L).Effects().fade_default_time = static_cast<float>(luaL_optnumber(L, 1, 1.0));
    return 0;
}

int FadeResetFadeTime(lua_State* L) {
    G(L).Effects().fade_default_time = 1.0f;
    return 0;
}

int FadeResetFadeColor(lua_State* L) {
    G(L).Effects().fade_color = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
    return 0;
}

int FadeIgnore(lua_State* L) {
    ScreenEffects& fx = G(L).Effects();
    fx.fade_ignore = !fx.fade_ignore;
    lua_pushboolean(L, fx.fade_ignore);
    return 1;
}

int FadeNoop(lua_State*) {
    return 0;
}

int FadeIsFadeProcessing(lua_State* L) {
    lua_pushboolean(L, G(L).Effects().IsFadeProcessing());
    return 1;
}

int FadeIsFadeOut(lua_State* L) {
    lua_pushboolean(L, G(L).Effects().IsFadeOut());
    return 1;
}

int DemoPlay(lua_State* L) {
    G(L).Demos().Play(Str(L, 1));
    return 0;
}

int DemoSetDemoTransform(lua_State* L) {
    glm::quat rotation(1.0f, 0.0f, 0.0f, 0.0f);
    glm::vec3 translation(0.0f);
    if (lua_istable(L, 2)) {
        lua_getfield(L, 2, "x");
        lua_getfield(L, 2, "y");
        lua_getfield(L, 2, "z");
        lua_getfield(L, 2, "w");
        rotation = glm::quat(static_cast<float>(lua_tonumber(L, -1)), static_cast<float>(lua_tonumber(L, -4)), static_cast<float>(lua_tonumber(L, -3)),
                             static_cast<float>(lua_tonumber(L, -2)));
        lua_pop(L, 4);
    }
    ReadVector3(L, 3, translation);
    G(L).Demos().SetDemoTransform(Str(L, 1), rotation, translation);
    return 0;
}

int DemoStopAll(lua_State* L) {
    G(L).Demos().StopAll();
    return 0;
}

int DemoIsDemoPlaying(lua_State* L) {
    lua_pushboolean(L, lua_gettop(L) >= 1 ? G(L).Demos().IsPlaying(Str(L, 1)) : G(L).Demos().IsAnyPlaying());
    return 1;
}

int ShDemoSkip(lua_State* L) {
    G(L).Demos().Skip(Str(L, 1));
    return 0;
}

int EffectEnableLut(lua_State* L) {
    G(L).Effects().lut_control = lua_toboolean(L, 1) != 0;
    return 0;
}

int EffectSetLut(lua_State* L) {
    G(L).Effects().lut = Str(L, 1);
    return 0;
}

int NazoSetCondition(lua_State* L) {
    G(L).Nazo().SetCondition(Str(L, 1));
    return 0;
}

int DebugGetEntity(lua_State* L) {
    Stage* stage = G(L).Stages().Find(Str(L, 1));
    if (!stage) {
        lua_pushnil(L);
        return 1;
    }
    for (const auto& file : stage->files) {
        if (const fox2::Entity* e = file->file->ByShortName(Str(L, 2))) {
            PushEntity(L, *stage, e, lua_toboolean(L, 3) != 0);
            return 1;
        }
    }
    lua_pushnil(L);
    return 1;
}

std::string TableString(lua_State* L, int index, const char* key) {
    if (!lua_istable(L, index)) {
        return {};
    }
    lua_getfield(L, index, key);
    std::string value = Str(L, -1);
    lua_pop(L, 1);
    return value;
}

int DebugDumpCollision(lua_State* L) {
    Game& game = G(L);
    std::ofstream out(Str(L, 1), std::ios::binary);
    for (const CollisionTriangle& t : game.Collision().Triangles()) {
        if (!game.Collision().OwnerActive(t.owner)) {
            continue;
        }
        out << t.a.x << ' ' << t.a.y << ' ' << t.a.z << ' ' << t.b.x << ' ' << t.b.y << ' ' << t.b.z << ' ' << t.c.x << ' ' << t.c.y << ' ' << t.c.z
            << ' ' << game.Collision().OwnerName(t.owner) << '\n';
    }
    game.Stages().ForEachStage([&](Stage& stage) {
        for (const auto& file : stage.files) {
            for (const TrapPlacement& trap : file->traps) {
                for (const glm::mat4& box : trap.boxes) {
                    const glm::mat4 w = stage.ToWorld(box);
                    out << "trap " << stage.label << ' ' << trap.name << ' ' << (stage.Body(trap.entity).enable ? 1 : 0);
                    for (int c = 0; c < 4; ++c) {
                        out << ' ' << w[c][0] << ' ' << w[c][1] << ' ' << w[c][2];
                    }
                    out << '\n';
                }
            }
        }
        glm::mat4 door;
        for (const char* name : {"startDoor", "endDoor", "door"}) {
            if (stage.ConnectorWorld(name, door)) {
                out << "conn " << stage.label << ' ' << name << ' ' << door[3][0] << ' ' << door[3][1] << ' ' << door[3][2] << '\n';
            }
        }
        out << "stage " << stage.label << ' ' << stage.id;
        for (int c = 0; c < 4; ++c) {
            out << ' ' << stage.file_to_world[c][0] << ' ' << stage.file_to_world[c][1] << ' ' << stage.file_to_world[c][2];
        }
        out << '\n';
    }, false);
    for (const SurfaceTriangle& t : game.Surfaces()) {
        out << "surface " << std::hex << t.material << std::dec << ' ' << t.a.x << ' ' << t.a.y << ' ' << t.a.z << ' ' << t.b.x << ' ' << t.b.y << ' '
            << t.b.z << ' ' << t.c.x << ' ' << t.c.y << ' ' << t.c.z << '\n';
    }
    const glm::vec3 p = game.GetPlayer().Feet();
    out << "player " << p.x << ' ' << p.y << ' ' << p.z << '\n';
    LogInfo("debug: collision dumped to {}", Str(L, 1));
    return 0;
}

int DebugSurface(lua_State* L) {
    Game& game = G(L);
    const glm::vec3 feet = game.GetPlayer().Feet();
    LogInfo("debug: surface material {:08X} at ({:.2f} {:.2f} {:.2f})", game.SurfaceMaterial(feet), feet.x, feet.y, feet.z);
    return 0;
}

int DebugRaycast(lua_State* L) {
    Game& game = G(L);
    const Player& player = game.GetPlayer();
    RayHit hit;
    const glm::vec3 origin = player.Feet() + glm::vec3(0.0f, static_cast<float>(luaL_optnumber(L, 1, 1.0)), 0.0f);
    const glm::vec3 direction = player.BodyForward();
    if (game.Collision().Raycast(origin, direction, 5.0f, hit)) {
        const CollisionTriangle& t = game.Collision().Triangles()[hit.triangle];
        LogInfo("raycast: {:.2f} m, owner {}, normal ({:.2f} {:.2f} {:.2f})", hit.distance, game.Collision().OwnerName(t.owner), hit.normal.x,
                hit.normal.y, hit.normal.z);
    } else {
        LogInfo("raycast: no hit");
    }
    return 0;
}

int GimmickAddPartsPath(lua_State* L) {
    G(L).Objects().AddPartsPath(TableString(L, 1, "partName"), TableString(L, 1, "path"));
    return 0;
}

int GimmickAddMotionPath(lua_State* L) {
    G(L).Objects().AddMotionPath(TableString(L, 1, "key"), TableString(L, 1, "path"));
    return 0;
}

int GameStatusSet(lua_State* L) {
    G(L).Status().Acquire(Str(L, 2), Str(L, 1));
    return 0;
}

int GameStatusReset(lua_State* L) {
    G(L).Status().Release(Str(L, 2), Str(L, 1));
    return 0;
}

int ParameterReloadTables(lua_State* L) {
    G(L).Parameters().LoadFromLua(L, 1);
    return 0;
}

int StageSceneGetPlayerPos(lua_State* L) {
    const glm::vec3 p = G(L).GetPlayer().Feet();
    lua_pushnumber(L, p.x);
    lua_pushnumber(L, p.y);
    lua_pushnumber(L, p.z);
    return 3;
}

int StageSceneNudgePlayer(lua_State* L) {
    const float dx = static_cast<float>(luaL_optnumber(L, 1, 0.0));
    const float dz = static_cast<float>(luaL_optnumber(L, 2, 0.0));
    Game& game = G(L);
    const glm::vec3 moved = game.GetPlayer().FollowHead(game.Collision(), glm::vec3(dx, 0.0f, dz));
    lua_pushnumber(L, moved.x);
    lua_pushnumber(L, moved.z);
    return 2;
}

int StageSceneGetPlayerLook(lua_State* L) {
    const Camera cam = G(L).GetCamera();
    const glm::vec3 f = cam.Forward();
    lua_pushnumber(L, f.x);
    lua_pushnumber(L, f.y);
    lua_pushnumber(L, f.z);
    lua_pushnumber(L, glm::degrees(cam.yaw));
    lua_pushnumber(L, glm::degrees(cam.pitch));
    return 5;
}

int StageSceneIsPointInView(lua_State* L) {
    const glm::vec3 pt(static_cast<float>(luaL_optnumber(L, 1, 0.0)),
                       static_cast<float>(luaL_optnumber(L, 2, 0.0)),
                       static_cast<float>(luaL_optnumber(L, 3, 0.0)));
    const float max_dist = static_cast<float>(luaL_optnumber(L, 4, 10.0));
    const float min_dot = static_cast<float>(luaL_optnumber(L, 5, 0.45));
    const Camera cam = G(L).GetCamera();
    const glm::vec3 delta = pt - cam.position;
    const float dist = glm::length(delta);
    bool visible = false;
    if (dist <= max_dist && dist > 1e-4f) {
        const float d = glm::dot(delta / dist, cam.Forward());
        visible = d >= min_dot;
    }
    lua_pushboolean(L, visible ? 1 : 0);
    return 1;
}

int StageSceneGetZoom(lua_State* L) {
    lua_pushnumber(L, G(L).GetPlayer().zoom);
    return 1;
}

int StageSceneIsActionPressed(lua_State* L) {
    const InputState& in = G(L).LastInput();
    const uint32_t mask = kPadZoom | kPadAction;
    lua_pushboolean(L, ((in.held | in.pressed) & mask) != 0 ? 1 : 0);
    return 1;
}

int StageSceneIsPushingToward(lua_State* L) {
    const Player& player = G(L).GetPlayer();
    const float dx = static_cast<float>(luaL_optnumber(L, 1, 0.0)), dz = static_cast<float>(luaL_optnumber(L, 2, 0.0));
    const float limit = glm::radians(static_cast<float>(luaL_optnumber(L, 3, 45.0)));
    bool pushing = false;
    if (std::abs(dx) + std::abs(dz) > 1e-6f && !player.LeftStickLocked() && player.StickMagnitude() > 0.2f) {
        float d = player.StickHeading() - std::atan2(dx, dz);
        d = std::remainder(d, 6.2831853f);
        pushing = std::abs(d) < limit;
    }
    lua_pushboolean(L, pushing ? 1 : 0);
    return 1;
}

int StageSceneGetMarker(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        if (const auto p = c->Marker(Str(L, 1))) {
            lua_pushnumber(L, p->x);
            lua_pushnumber(L, p->y);
            lua_pushnumber(L, p->z);
            return 3;
        }
    }
    lua_pushnil(L);
    return 1;
}

int StageSceneLoadProp(lua_State* L) {
    bool ok = false;
    if (ConceptLoop* c = G(L).Concept()) {
        const std::string vac = lua_isstring(L, 3) ? Str(L, 3) : std::string();
        ok = c->LoadProp(Str(L, 1), Str(L, 2), vac);
    }
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int StageSceneSetPropVisible(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        c->SetPropVisible(Str(L, 1), lua_toboolean(L, 2) != 0);
    }
    return 0;
}

int StageSceneSetPropTransform(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const glm::vec3 pos(static_cast<float>(luaL_optnumber(L, 2, 0.0)),
                            static_cast<float>(luaL_optnumber(L, 3, 0.0)),
                            static_cast<float>(luaL_optnumber(L, 4, 0.0)));
        const glm::vec3 rot(static_cast<float>(luaL_optnumber(L, 5, 0.0)),
                            static_cast<float>(luaL_optnumber(L, 6, 0.0)),
                            static_cast<float>(luaL_optnumber(L, 7, 0.0)));
        const glm::vec3 scl(static_cast<float>(luaL_optnumber(L, 8, 1.0)),
                            static_cast<float>(luaL_optnumber(L, 9, 1.0)),
                            static_cast<float>(luaL_optnumber(L, 10, 1.0)));
        c->SetPropTransform(Str(L, 1), pos, rot, scl);
    }
    return 0;
}

int StageSceneSetPropMatrix(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        glm::mat4 m(1.0f);
        for (int row = 0; row < 4; ++row) {
            for (int col = 0; col < 4; ++col) {
                const int arg = 2 + row * 4 + col;
                const float def = (row == col) ? 1.0f : 0.0f;
                m[col][row] = static_cast<float>(luaL_optnumber(L, arg, def));
            }
        }
        c->SetPropMatrix(Str(L, 1), m);
    }
    return 0;
}

int StageSceneSetPropMaterialScale(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        c->SetPropMaterialScale(Str(L, 1), Str(L, 2), static_cast<float>(luaL_optnumber(L, 3, 1.0)));
    }
    return 0;
}

int StageSceneSetPropTint(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const glm::vec4 tint(static_cast<float>(luaL_optnumber(L, 2, 1.0)),
                             static_cast<float>(luaL_optnumber(L, 3, 1.0)),
                             static_cast<float>(luaL_optnumber(L, 4, 1.0)),
                             static_cast<float>(luaL_optnumber(L, 5, 1.0)));
        c->SetPropTint(Str(L, 1), tint);
    }
    return 0;
}

int StageSceneSetToyPower(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) c->SetToyPower(static_cast<float>(luaL_checknumber(L, 1)));
    return 0;
}

int StageSceneReducedFlashing(lua_State* L) {
    lua_pushboolean(L, G(L).ReducedFlashing());
    return 1;
}

int StageSceneSetSwarm(lua_State* L) {
    ConceptLoop* c = G(L).Concept();
    if (!c) return 0;
    if (lua_gettop(L) < 2) {
        c->Swarm().Hide();
        return 0;
    }
    c->Swarm().SetClock(static_cast<float>(luaL_checknumber(L, 1)), static_cast<float>(luaL_checknumber(L, 2)),
                        glm::vec3(static_cast<float>(luaL_optnumber(L, 3, 1.0)), static_cast<float>(luaL_optnumber(L, 4, 1.0)),
                                  static_cast<float>(luaL_optnumber(L, 5, 1.0))));
    return 0;
}

int StageSceneSwarmSize(lua_State* L) {
    const ConceptLoop* c = G(L).Concept();
    lua_pushinteger(L, c ? static_cast<lua_Integer>(const_cast<ConceptLoop*>(c)->Swarm().Animals()) : 0);
    return 1;
}

int StageSceneSwarmRush(lua_State* L) {
    glm::vec3 at{0.0f};
    float strength = 0.0f;
    ConceptLoop* c = G(L).Concept();
    if (!c || !c->Swarm().TakeRush(at, strength)) return 0;
    lua_pushnumber(L, at.x);
    lua_pushnumber(L, at.y);
    lua_pushnumber(L, at.z);
    lua_pushnumber(L, strength);
    return 4;
}

int StageSceneSetAirDust(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        c->SetAirDust(lua_toboolean(L, 1) != 0);
    }
    return 0;
}

int StageSceneSetPropAnimFrame(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        c->SetPropAnimFrame(Str(L, 1), static_cast<float>(luaL_optnumber(L, 2, 0.0)));
    }
    return 0;
}

int StageSceneSetPropAnimPlayback(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const bool playing = lua_toboolean(L, 2) != 0;
        const float speed = static_cast<float>(luaL_optnumber(L, 3, 1.0));
        const bool loop = lua_isnone(L, 4) ? true : (lua_toboolean(L, 4) != 0);
        c->SetPropAnimPlayback(Str(L, 1), playing, speed, loop);
    }
    return 0;
}

int StageSceneGetPropAnimInfo(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        uint32_t frame_count = 0;
        float fps = 0.0f;
        float start_frame = 0.0f;
        float current_frame = 0.0f;
        if (c->GetPropAnimInfo(Str(L, 1), frame_count, fps, start_frame, current_frame)) {
            lua_pushnumber(L, static_cast<lua_Number>(frame_count));
            lua_pushnumber(L, fps);
            lua_pushnumber(L, start_frame);
            lua_pushnumber(L, current_frame);
            return 4;
        }
    }
    lua_pushnil(L);
    return 1;
}

int StageSceneGetConceptFlag(lua_State* L) {
    bool enabled = false;
    if (ConceptLoop* c = G(L).Concept()) {
        enabled = c->GetConceptFlag(Str(L, 1));
    }
    lua_pushboolean(L, enabled ? 1 : 0);
    return 1;
}

int StageSceneSetConceptFlag(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        c->SetConceptFlag(Str(L, 1), lua_toboolean(L, 2) != 0);
    }
    return 0;
}

int StageSceneSetLight(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const bool enabled = lua_toboolean(L, 2) != 0;
        const float intensity = static_cast<float>(luaL_optnumber(L, 3, 0.0));
        const glm::vec3 color(static_cast<float>(luaL_optnumber(L, 4, 1.0)),
                              static_cast<float>(luaL_optnumber(L, 5, 1.0)),
                              static_cast<float>(luaL_optnumber(L, 6, 1.0)));
        c->SetLight(Str(L, 1), enabled, intensity, color);
    }
    return 0;
}

int StageSceneSetLightScales(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        c->SetLightScales(Str(L, 1), static_cast<float>(luaL_optnumber(L, 2, 1.0)), static_cast<float>(luaL_optnumber(L, 3, 1.0)));
    }
    return 0;
}

int StageSceneSetLightPos(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const glm::vec3 pos(static_cast<float>(luaL_optnumber(L, 2, 0.0)),
                            static_cast<float>(luaL_optnumber(L, 3, 0.0)),
                            static_cast<float>(luaL_optnumber(L, 4, 0.0)));
        c->SetLightPos(Str(L, 1), pos);
    }
    return 0;
}

int StageSceneSetLightAim(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const glm::vec3 dir(static_cast<float>(luaL_optnumber(L, 2, 0.0)),
                            static_cast<float>(luaL_optnumber(L, 3, -1.0)),
                            static_cast<float>(luaL_optnumber(L, 4, 0.0)));
        const float umbra = static_cast<float>(luaL_optnumber(L, 5, 0.0));
        const float penumbra = static_cast<float>(luaL_optnumber(L, 6, 0.0));
        const float range = static_cast<float>(luaL_optnumber(L, 7, 0.0));
        c->SetLightAim(Str(L, 1), dir, umbra, penumbra, range);
    }
    return 0;
}

int StageSceneSetLook(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        c->SetLook(Str(L, 1), static_cast<float>(luaL_optnumber(L, 2, 1.0)));
    }
    return 0;
}

int StageSceneSetAtmosphere(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const float density = static_cast<float>(luaL_optnumber(L, 1, 0.018));
        const glm::vec3 fog(static_cast<float>(luaL_optnumber(L, 2, 0.04)),
                            static_cast<float>(luaL_optnumber(L, 3, 0.06)),
                            static_cast<float>(luaL_optnumber(L, 4, 0.09)));
        const float near_d = static_cast<float>(luaL_optnumber(L, 5, 1.5));
        const float far_d = static_cast<float>(luaL_optnumber(L, 6, 26.0));
        const glm::vec3 lift(static_cast<float>(luaL_optnumber(L, 7, 0.012)),
                             static_cast<float>(luaL_optnumber(L, 8, 0.018)),
                             static_cast<float>(luaL_optnumber(L, 9, 0.026)));
        c->SetAtmosphere(density, fog, near_d, far_d, lift);
    }
    return 0;
}

int StageSceneSetGrade(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const glm::vec3 color_scale(static_cast<float>(luaL_optnumber(L, 1, 0.94)),
                                    static_cast<float>(luaL_optnumber(L, 2, 1.01)),
                                    static_cast<float>(luaL_optnumber(L, 3, 1.09)));
        const float exposure_ev = static_cast<float>(luaL_optnumber(L, 4, -0.35));
        const float start_slope = static_cast<float>(luaL_optnumber(L, 5, 0.36));
        const float end_slope = static_cast<float>(luaL_optnumber(L, 6, 0.58));
        const glm::vec3 ambient(static_cast<float>(luaL_optnumber(L, 7, 0.018)),
                                static_cast<float>(luaL_optnumber(L, 8, 0.022)),
                                static_cast<float>(luaL_optnumber(L, 9, 0.028)));
        const float grain = static_cast<float>(luaL_optnumber(L, 10, 0.70));
        const bool pinned = lua_toboolean(L, 11) != 0;
        c->SetGrade(color_scale, exposure_ev, start_slope, end_slope, ambient, grain, pinned);
    }
    return 0;
}

int StageSceneSetBloom(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const float weight = static_cast<float>(luaL_optnumber(L, 1, 1.2));
        const float extraction = static_cast<float>(luaL_optnumber(L, 2, 2.0));
        const float size = static_cast<float>(luaL_optnumber(L, 3, 2.0));
        c->SetBloom(weight, extraction, size);
    }
    return 0;
}

int StageSceneSetDof(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const bool enabled = lua_toboolean(L, 1) != 0;
        const float focus_dist = static_cast<float>(luaL_optnumber(L, 2, 0.0));
        const float aperture = static_cast<float>(luaL_optnumber(L, 3, 3.4));
        const float focal_length = static_cast<float>(luaL_optnumber(L, 4, 34.0));
        const bool near_disable = lua_toboolean(L, 5) != 0;
        const float near_limit = static_cast<float>(luaL_optnumber(L, 6, 0.0));
        c->SetDof(enabled, focus_dist, aperture, focal_length, near_disable, near_limit);
    }
    return 0;
}

int StageSceneSetDofFocusTarget(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const bool enabled = lua_toboolean(L, 1) != 0;
        const float x = static_cast<float>(luaL_optnumber(L, 2, 0.0));
        const float y = static_cast<float>(luaL_optnumber(L, 3, 0.0));
        const float z = static_cast<float>(luaL_optnumber(L, 4, 0.0));
        c->SetDofFocusTarget(enabled, glm::vec3(x, y, z));
    }
    return 0;
}

int StageSceneSetMotionBlur(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const float shutter = static_cast<float>(luaL_optnumber(L, 1, 1.0 / 42.0));
        c->SetMotionBlur(shutter);
    }
    return 0;
}

int StageSceneSetGiBoost(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const float boost = static_cast<float>(luaL_optnumber(L, 1, 1.65));
        c->SetGiBoost(boost);
    }
    return 0;
}

int StageSceneSetLens(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const float ca_px = static_cast<float>(luaL_optnumber(L, 1, 0.85));
        const float vignette = static_cast<float>(luaL_optnumber(L, 2, 0.24));
        const float softness = static_cast<float>(luaL_optnumber(L, 3, 0.22));
        const float smear_px = static_cast<float>(luaL_optnumber(L, 4, 0.0));
        const float smear_deg = static_cast<float>(luaL_optnumber(L, 5, 0.0));
        c->SetLens(ca_px, vignette, softness, smear_px, smear_deg);
    }
    return 0;
}

int StageSceneSetFilmicGrade(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const float sat = static_cast<float>(luaL_optnumber(L, 1, 0.86));
        const float contrast = static_cast<float>(luaL_optnumber(L, 2, 0.90));
        const float hi_roll = static_cast<float>(luaL_optnumber(L, 3, 0.45));
        const float mid_gamma = static_cast<float>(luaL_optnumber(L, 4, 1.00));
        const glm::vec3 sh(static_cast<float>(luaL_optnumber(L, 5, 1.0)),
                           static_cast<float>(luaL_optnumber(L, 6, 1.0)),
                           static_cast<float>(luaL_optnumber(L, 7, 1.0)));
        const glm::vec3 hi(static_cast<float>(luaL_optnumber(L, 8, 1.0)),
                           static_cast<float>(luaL_optnumber(L, 9, 1.0)),
                           static_cast<float>(luaL_optnumber(L, 10, 1.0)));
        glm::vec3 lift(-1.0f);
        if (lua_isnumber(L, 11)) {
            lift = glm::vec3(static_cast<float>(luaL_optnumber(L, 11, 0.0)),
                             static_cast<float>(luaL_optnumber(L, 12, 0.0)),
                             static_cast<float>(luaL_optnumber(L, 13, 0.0)));
        }
        c->SetFilmicGrade(sat, contrast, hi_roll, mid_gamma, sh, hi, lift);
    }
    return 0;
}

int StageSceneSetBurntWhite(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) c->SetBurntWhite(static_cast<float>(luaL_optnumber(L, 1, 0.0)));
    return 0;
}

int StageSceneSetHaze(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const float scatter = static_cast<float>(luaL_optnumber(L, 1, 0.045));
        const float aniso = static_cast<float>(luaL_optnumber(L, 2, 0.50));
        const float h_falloff = static_cast<float>(luaL_optnumber(L, 3, 0.40));
        const float max_dist = static_cast<float>(luaL_optnumber(L, 4, 14.0));
        const float base_y = static_cast<float>(luaL_optnumber(L, 5, 0.0));
        const glm::vec3 tint(static_cast<float>(luaL_optnumber(L, 6, 1.0)),
                             static_cast<float>(luaL_optnumber(L, 7, 1.0)),
                             static_cast<float>(luaL_optnumber(L, 8, 1.0)));
        c->SetHaze(scatter, aniso, h_falloff, max_dist, base_y, tint);
    }
    return 0;
}

int StageSceneSetVolSmoke(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const float density = static_cast<float>(luaL_optnumber(L, 1, 0.0));
        const glm::vec3 center(static_cast<float>(luaL_optnumber(L, 2, 0.0)),
                               static_cast<float>(luaL_optnumber(L, 3, 0.0)),
                               static_cast<float>(luaL_optnumber(L, 4, 0.0)));
        const glm::vec3 extents(static_cast<float>(luaL_optnumber(L, 5, 1.0)),
                                static_cast<float>(luaL_optnumber(L, 6, 1.0)),
                                static_cast<float>(luaL_optnumber(L, 7, 1.0)));
        const float h_falloff = static_cast<float>(luaL_optnumber(L, 8, 1.0));
        const float floor_y = static_cast<float>(luaL_optnumber(L, 9, 0.0));
        const glm::vec3 albedo(static_cast<float>(luaL_optnumber(L, 10, 0.75)),
                               static_cast<float>(luaL_optnumber(L, 11, 0.78)),
                               static_cast<float>(luaL_optnumber(L, 12, 0.82)));
        const float ambient = static_cast<float>(luaL_optnumber(L, 13, 0.15));
        const float light_gain = static_cast<float>(luaL_optnumber(L, 14, 1.2));
        const float noise_scale = static_cast<float>(luaL_optnumber(L, 15, 0.9));
        const float phase = static_cast<float>(luaL_optnumber(L, 16, 0.0));
        c->SetVolSmoke(density, center, extents, h_falloff, floor_y, albedo, ambient, light_gain, noise_scale, phase);
    }
    return 0;
}

int StageSceneSetPuff(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        if (lua_gettop(L) == 0) {
            c->ClearPuffs();
            return 0;
        }
        float v[8];
        for (int i = 0; i < 8; ++i) v[i] = static_cast<float>(luaL_optnumber(L, i + 2, 0.0));
        c->SetPuff(static_cast<int>(luaL_checkinteger(L, 1)), {v[0], v[1], v[2]}, v[3], {v[4], v[5], v[6]}, v[7]);
    }
    return 0;
}

int StageSceneSetChaseRunning(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) c->SetChaseRunning(lua_toboolean(L, 1) != 0);
    return 0;
}

int StageSceneSetCameraShake(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        c->SetCameraShake(static_cast<float>(luaL_optnumber(L, 1, 0.0)),
                          static_cast<float>(luaL_optnumber(L, 2, 0.0)));
    }
    return 0;
}

int StageSceneSetCameraTremble(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        c->SetCameraTremble(static_cast<float>(luaL_optnumber(L, 1, 0.0)));
    }
    return 0;
}

int StageSceneSetTitleOverlay(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        c->SetTitleOverlay(Str(L, 1), Str(L, 2),
                           static_cast<float>(luaL_optnumber(L, 3, 0.0)),
                           static_cast<float>(luaL_optnumber(L, 4, 0.0)),
                           static_cast<float>(luaL_optnumber(L, 5, 0.0)));
    }
    return 0;
}

int StageSceneSampleFig1cPose(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        std::array<float, 16> m{};
        if (c->SampleFig1cPose(static_cast<int>(luaL_optinteger(L, 1, 861)), m)) {
            lua_createtable(L, 16, 0);
            for (int i = 0; i < 16; ++i) {
                lua_pushnumber(L, static_cast<lua_Number>(m[i]));
                lua_rawseti(L, -2, i + 1);
            }
            return 1;
        }
    }
    lua_pushnil(L);
    return 1;
}

int StageSceneSampleFig1cBall(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        glm::vec3 b(0.0f);
        if (c->SampleFig1cBall(static_cast<int>(luaL_optinteger(L, 1, 777)), b)) {
            lua_pushnumber(L, b.x);
            lua_pushnumber(L, b.y);
            lua_pushnumber(L, b.z);
            return 3;
        }
    }
    return 0;
}

int StageSceneSampleFig1cKeyEnergy(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        float e = 400.0f;
        if (c->SampleFig1cKeyEnergy(static_cast<int>(luaL_optinteger(L, 1, 861)), e)) {
            lua_pushnumber(L, e);
            return 1;
        }
    }
    lua_pushnil(L);
    return 1;
}

int StageSceneSampleShot1cDoorAngle(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        float deg = 42.0f;
        if (c->SampleShot1cDoorAngle(static_cast<int>(luaL_optinteger(L, 1, 777)), deg)) {
            lua_pushnumber(L, deg);
            return 1;
        }
    }
    lua_pushnil(L);
    return 1;
}

int StageScenePlayAudio(lua_State* L) {
    uint32_t handle = 0;
    if (ConceptLoop* c = G(L).Concept()) {
        glm::vec3 pos(0.0f);
        const glm::vec3* pos_ptr = nullptr;
        if (lua_istable(L, 2)) {
            lua_rawgeti(L, 2, 1);
            pos.x = static_cast<float>(lua_tonumber(L, -1));
            lua_rawgeti(L, 2, 2);
            pos.y = static_cast<float>(lua_tonumber(L, -1));
            lua_rawgeti(L, 2, 3);
            pos.z = static_cast<float>(lua_tonumber(L, -1));
            lua_pop(L, 3);
            pos_ptr = &pos;
        }
        const float volume = static_cast<float>(luaL_optnumber(L, 3, 1.0));
        const bool loop = lua_toboolean(L, 4) != 0;
        const std::string donor = lua_isstring(L, 5) ? Str(L, 5) : std::string();
        handle = c->PlayAudio(Str(L, 1), pos_ptr, volume, loop, donor);
    }
    lua_pushnumber(L, static_cast<lua_Number>(handle));
    return 1;
}

int StageSceneSetAmbienceGain(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const auto handle = static_cast<uint32_t>(luaL_checkinteger(L, 1));
        c->SetAmbienceGain(handle, static_cast<float>(luaL_checknumber(L, 2)));
    }
    return 0;
}

int StageSceneStopAudio(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const uint32_t handle = static_cast<uint32_t>(luaL_optnumber(L, 1, 0.0));
        const float fade = static_cast<float>(luaL_optnumber(L, 2, 0.2));
        c->StopAudio(handle, fade);
    }
    return 0;
}

int StageSceneFinishLoop(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        c->RequestFinish();
    }
    return 0;
}

int StageSceneLoadEndSet(lua_State* L) {
    bool ok = false;
    if (ConceptLoop* c = G(L).Concept()) {
        ok = c->LoadEndSet(Str(L, 1));
    }
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int StageSceneReloadMainScene(lua_State* L) {
    bool ok = false;
    if (ConceptLoop* c = G(L).Concept()) {
        ok = c->ReloadMainScene();
    }
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int StageSceneSetCollisionOwnerActive(lua_State* L) {
    bool ok = false;
    if (ConceptLoop* c = G(L).Concept()) {
        ok = c->SetCollisionOwnerActive(Str(L, 1), lua_toboolean(L, 2) != 0);
    }
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int StageSceneWarpPlayer(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const glm::vec3 pos(static_cast<float>(luaL_optnumber(L, 1, 0.0)),
                            static_cast<float>(luaL_optnumber(L, 2, 0.0)),
                            static_cast<float>(luaL_optnumber(L, 3, 0.0)));
        const float yaw_deg = static_cast<float>(luaL_optnumber(L, 4, 0.0));
        const float pitch_deg = static_cast<float>(luaL_optnumber(L, 5, 0.0));
        c->WarpPlayer(pos, yaw_deg, pitch_deg);
    }
    return 0;
}

int StageSceneReadConceptFile(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        if (const auto text = c->ReadConceptFile(Str(L, 1))) {
            lua_pushlstring(L, text->data(), text->size());
            return 1;
        }
    }
    lua_pushnil(L);
    return 1;
}

int StageSceneConsumeDebugKey(lua_State* L) {
    bool pressed = false;
    if (ConceptLoop* c = G(L).Concept()) {
        pressed = c->ConsumeDebugKey(Str(L, 1));
    }
    lua_pushboolean(L, pressed ? 1 : 0);
    return 1;
}

int StageSceneTriggerLisaJumpscare(lua_State* L) {
    bool ok = false;
    if (ConceptLoop* c = G(L).Concept()) {
        ok = c->TriggerLisaJumpscare();
    }
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int StageSceneIsLisaJumpscarePlaying(lua_State* L) {
    bool playing = false;
    if (ConceptLoop* c = G(L).Concept()) {
        playing = c->IsLisaJumpscarePlaying();
    }
    lua_pushboolean(L, playing ? 1 : 0);
    return 1;
}

int StageSceneSetBigZoom(lua_State* L) {
    if (ConceptLoop* c = G(L).Concept()) {
        const bool enabled = lua_toboolean(L, 1) != 0;
        const float target = lua_isnumber(L, 2) ? static_cast<float>(lua_tonumber(L, 2)) : 2.0f;
        c->SetBigZoom(enabled, target, static_cast<float>(luaL_optnumber(L, 3, 0.0)));
    }
    return 0;
}

}

void RegisterGameBindings(LuaVm& vm, Game& game) {
    lua_State* L = vm.State();
    lua_pushlightuserdata(L, &game);
    lua_setfield(L, LUA_REGISTRYINDEX, kGameKey);

    const luaL_Reg fox[] = {{"Log", FoxLog}, {nullptr, nullptr}};
    vm.RegisterModule("Fox", fox);
    const luaL_Reg floor[] = {
        {"IsCurrentFloorName", FloorIsCurrentFloorName}, {"GetLoopCount", FloorGetLoopCount}, {"SetFloorLevel", FloorSetFloorLevel},
        {"SubFloorLevel", FloorSubFloorLevel}, {"AddFloorLevel", FloorAddFloorLevel}, {"GetFloorLevel", FloorGetFloorLevel},
        {"SetFloorLevelAndName", FloorSetFloorLevelAndName}, {"RelocateGimmicks", FloorRelocateGimmicks},
        {"StartNazoTrueEnd", FloorStartNazoTrueEnd}, {"GoNextFloor", FloorGoNextFloor}, {nullptr, nullptr},
    };
    vm.RegisterModule("GameFloorLevel", floor);
    const luaL_Reg system[] = {
        {"SoundPostEvent", SystemSoundPostEvent}, {"SoundPostEvent2D", SystemSoundPostEvent2D}, {"CallBGM", SystemCallBGM},
        {"StopBGM", SystemStopBGM}, {"IsPlayingBGM", SystemIsPlayingBGM}, {"PadEnable", SystemPadEnable}, {nullptr, nullptr},
    };
    vm.RegisterModule("GameSystem", system);
    const luaL_Reg sound[] = {{"RegisterAnimEvent", SoundRegisterAnimEvent}, {nullptr, nullptr}};
    vm.RegisterModule("SoundDaemon", sound);
    const luaL_Reg object[] = {{"GetGameObjectId", ObjectGetGameObjectId}, {"SendCommand", ObjectSendCommand}, {nullptr, nullptr}};
    vm.RegisterModule("GameObject", object);
    vm.SetModuleNumber("GameObject", "NULL_ID", GameObjects::kNullId);
    const luaL_Reg main_control[] = {
        {"LoadStage", MainLoadStage}, {"ChangeStageId", MainChangeStageId}, {"ChangeStageLabel", MainChangeStageId},
        {"ActivateStage", MainActivateStage}, {"DeactivateStage", MainDeactivateStage}, {"UnloadStage", MainUnloadStage},
        {"SetNextStageByPath", MainSetNextStageByPath}, {"UnloadStageAll", MainUnloadStageAll}, {"IsGuiEditor", MainIsGuiEditor},
        {nullptr, nullptr},
    };
    vm.RegisterModule("ShGameMainControl", main_control);
    const luaL_Reg controller[] = {
        {"ChangeGameStep", ControllerChangeGameStep}, {"SendMessage", ControllerSendMessage},
        {"VisibleControlSubtitle", ControllerVisibleControlSubtitle}, {"StartFullScreenBlur", ControllerStartFullScreenBlur},
        {"StopFullScreenBlur", ControllerStopFullScreenBlur}, {"FinishEndingRestartGame", ControllerFinishEndingRestartGame},
        {"DisableOption", ControllerDisableOption}, {"GotoGameOver", ControllerGotoGameOver}, {"GotoEnding", ControllerGotoEnding},
        {"ResetGame", ControllerResetGame}, {"SaveGame", ControllerSaveGame}, {nullptr, nullptr},
    };
    vm.RegisterModule("GameController", controller);
    const luaL_Reg fade[] = {
        {"SetFadeColor", FadeSetFadeColor}, {"CallFadeOut", FadeCallFadeOut}, {"CallFadeIn", FadeCallFadeIn},
        {"FadeCustomSetting", FadeCustomSetting}, {"CallStrongFadeOut", FadeCallStrongFadeOut}, {"IsFadeProcessing", FadeIsFadeProcessing},
        {"IsFadeOut", FadeIsFadeOut}, {"SetFadeTime", FadeSetFadeTime}, {"ResetFadeTime", FadeResetFadeTime}, {"ResetFadeColor", FadeResetFadeColor},
        {"FadeIgnore", FadeIgnore}, {"InitFadeSetting", FadeNoop}, {"FadeSettingDump", FadeNoop}, {nullptr, nullptr},
    };
    vm.RegisterModule("FadeFunction", fade);
    const luaL_Reg demo[] = {
        {"Play", DemoPlay}, {"SetDemoTransform", DemoSetDemoTransform}, {"StopAll", DemoStopAll}, {"IsDemoPlaying", DemoIsDemoPlaying},
        {nullptr, nullptr},
    };
    vm.RegisterModule("DemoDaemon", demo);
    const luaL_Reg sh_demo[] = {{"Skip", ShDemoSkip}, {nullptr, nullptr}};
    vm.RegisterModule("ShDemo", sh_demo);
    const luaL_Reg effect[] = {{"EnableColorCorrectionLutControl", EffectEnableLut}, {"SetColorCorrectionLut", EffectSetLut}, {nullptr, nullptr}};
    vm.RegisterModule("TppEffectUtility", effect);
    const luaL_Reg nazo[] = {{"SetCondition", NazoSetCondition}, {nullptr, nullptr}};
    vm.RegisterModule("ShNazoManager", nazo);
    const luaL_Reg gimmick[] = {{"AddPartsPath", GimmickAddPartsPath}, {"AddMotionPath", GimmickAddMotionPath}, {nullptr, nullptr}};
    vm.RegisterModule("Gimmick", gimmick);
    const luaL_Reg debug[] = {{"GetEntity", DebugGetEntity}, {"Raycast", DebugRaycast}, {"DumpCollision", DebugDumpCollision}, {"Surface", DebugSurface}, {nullptr, nullptr}};
    vm.RegisterModule("PtDebug", debug);
    const luaL_Reg status[] = {{"Set", GameStatusSet}, {"Reset", GameStatusReset}, {nullptr, nullptr}};
    vm.RegisterModule("ShGameStatus", status);
    const luaL_Reg parameter[] = {{"ReloadParameterTables", ParameterReloadTables}, {nullptr, nullptr}};
    vm.RegisterModule("ShParameter", parameter);
    const luaL_Reg stage_scene[] = {
        {"GetPlayerPos", StageSceneGetPlayerPos},
        {"NudgePlayer", StageSceneNudgePlayer},
        {"GetPlayerLook", StageSceneGetPlayerLook},
        {"IsPointInView", StageSceneIsPointInView},
        {"GetZoom", StageSceneGetZoom},
        {"IsActionPressed", StageSceneIsActionPressed},
        {"IsPushingToward", StageSceneIsPushingToward},
        {"GetMarker", StageSceneGetMarker},
        {"LoadProp", StageSceneLoadProp},
        {"SetPropVisible", StageSceneSetPropVisible},
        {"SetPropTransform", StageSceneSetPropTransform},
        {"SetPropMatrix", StageSceneSetPropMatrix},
        {"SetPropTint", StageSceneSetPropTint},
        {"SetToyPower", StageSceneSetToyPower},
        {"ReducedFlashing", StageSceneReducedFlashing},
        {"SetPropMaterialScale", StageSceneSetPropMaterialScale},
        {"SetAirDust", StageSceneSetAirDust},
        {"SetSwarm", StageSceneSetSwarm},
        {"SwarmSize", StageSceneSwarmSize},
        {"SwarmRush", StageSceneSwarmRush},
        {"SetPropAnimFrame", StageSceneSetPropAnimFrame},
        {"SetPropAnimPlayback", StageSceneSetPropAnimPlayback},
        {"GetPropAnimInfo", StageSceneGetPropAnimInfo},
        {"GetConceptFlag", StageSceneGetConceptFlag},
        {"SetConceptFlag", StageSceneSetConceptFlag},
        {"SetLight", StageSceneSetLight},
        {"SetLightPos", StageSceneSetLightPos},
        {"SetLightScales", StageSceneSetLightScales},
        {"SetLightAim", StageSceneSetLightAim},
        {"SetLook", StageSceneSetLook},
        {"SetAtmosphere", StageSceneSetAtmosphere},
        {"SetGrade", StageSceneSetGrade},
        {"SetBloom", StageSceneSetBloom},
        {"SetDof", StageSceneSetDof},
        {"SetDofFocusTarget", StageSceneSetDofFocusTarget},
        {"SetMotionBlur", StageSceneSetMotionBlur},
        {"SetGiBoost", StageSceneSetGiBoost},
        {"SetLens", StageSceneSetLens},
        {"SetFilmicGrade", StageSceneSetFilmicGrade},
        {"SetBurntWhite", StageSceneSetBurntWhite},
        {"SetHaze", StageSceneSetHaze},
        {"SetVolSmoke", StageSceneSetVolSmoke},
        {"SetPuff", StageSceneSetPuff},
        {"SetChaseRunning", StageSceneSetChaseRunning},
        {"SetCameraShake", StageSceneSetCameraShake},
        {"SetCameraTremble", StageSceneSetCameraTremble},
        {"SetTitleOverlay", StageSceneSetTitleOverlay},
        {"SampleFig1cPose", StageSceneSampleFig1cPose},
        {"SampleFig1cBall", StageSceneSampleFig1cBall},
        {"SampleFig1cKeyEnergy", StageSceneSampleFig1cKeyEnergy},
        {"SampleShot1cDoorAngle", StageSceneSampleShot1cDoorAngle},
        {"PlayAudio", StageScenePlayAudio},
        {"SetAmbienceGain", StageSceneSetAmbienceGain},
        {"StopAudio", StageSceneStopAudio},
        {"FinishLoop", StageSceneFinishLoop},
        {"LoadEndSet", StageSceneLoadEndSet},
        {"ReloadMainScene", StageSceneReloadMainScene},
        {"SetCollisionOwnerActive", StageSceneSetCollisionOwnerActive},
        {"WarpPlayer", StageSceneWarpPlayer},
        {"ReadConceptFile", StageSceneReadConceptFile},
        {"ConsumeDebugKey", StageSceneConsumeDebugKey},
        {"TriggerLisaJumpscare", StageSceneTriggerLisaJumpscare},
        {"IsLisaJumpscarePlaying", StageSceneIsLisaJumpscarePlaying},
        {"SetBigZoom", StageSceneSetBigZoom},
        {nullptr, nullptr},
    };
    vm.RegisterModule("StageScene", stage_scene);
}

}
