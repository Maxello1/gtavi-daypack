#include "fit.hpp"
#include <algorithm>
#include <cstdio>

namespace dp {
namespace {

constexpr const char* models[] = {"Backpack A (static)", "Backpack B (static)", "Rucksack"};
constexpr const char* animationModes[] = {"Off", "Bag only", "Steady carry", "Native pair (test)"};
constexpr const char* mounts[] = {"Root", "Upper spine", "Mid spine", "Custom (INI)"};
constexpr const char* strapModes[] = {"On bag", "Outfit WS05", "Outfit regular"};
// ViceHook's upper-case ELF bone tags for SKEL_SPINE3 and SKEL_SPINE2.
constexpr int mountTags[] = {0, 0x384D, 0x384C};
struct Axis {
    const char* label;
    const char* help;
    size_t index;
    KeroItem handle{};
};
Axis axes[] = {
    {"Right", "Move sideways. Negative goes left on the root.", 0},
    {"Forward", "Move front to back. Increase to pull a floating pack closer on the root.", 1},
    {"Up", "Raise or lower the backpack. Spine presets compensate for the bone's sideways orientation.", 2},
    {"Pitch", "Tilt the backpack around its local X axis.", 3},
    {"Roll", "Tilt the backpack around its local Y axis.", 4},
    {"Yaw", "Turn the backpack around its local Z axis.", 5},
};

struct Editor {
    const KeroseneApiV1* api{};
    Menu* menu{};
    KeroItem model{}, mount{}, animation{}, straps{};
    int custom{-1};
    bool syncing{};
} editor;

int mountIndex(int tag) {
    for (int i = 0; i < 3; ++i) if (tag == mountTags[i]) return i;
    return 3;
}

void sync(const Style& fit);

void KEROSENE_CALL modelChanged(void*, int32_t index) {
    if (!editor.menu || editor.syncing || index < 0 || index >= 3) return;
    sync(editor.menu->forModel(index + 1));
}

void KEROSENE_CALL strapsChanged(void*, int32_t index) {
    if (!editor.menu || editor.syncing || index < 0 || index > 2) return;
    auto next = editor.menu->fit();
    next.straps = static_cast<Straps>(index);
    editor.menu->preview(next, GetTickCount64());
}

void KEROSENE_CALL animationChanged(void*, int32_t index) {
    if (!editor.menu || editor.syncing || index < 0 || index > 3) return;
    auto next = editor.menu->fit();
    next.animation = static_cast<Animation>(index);
    editor.menu->preview(next, GetTickCount64());
}

void KEROSENE_CALL mountChanged(void*, int32_t index) {
    if (!editor.menu || editor.syncing || index < 0 || index > 3 || (index == 3 && editor.custom < 0)) return;
    auto next = editor.menu->fit();
    next.bone = index == 3 ? editor.custom : mountTags[index];
    editor.menu->preview(next, GetTickCount64());
}

void KEROSENE_CALL adjust(void* user, int32_t value) {
    if (!editor.menu || editor.syncing) return;
    const auto index = static_cast<Axis*>(user)->index;
    auto next = editor.menu->fit();
    next.axes[index] = std::clamp(value, -Style::limit(index), Style::limit(index));
    editor.menu->preview(next, GetTickCount64());
}

void sync(const Style& fit) {
    editor.syncing = true;
    const auto& api = *editor.api;
    api.item_set_list(api.context, editor.model, fit.model - 1);
    api.item_set_list(api.context, editor.animation, static_cast<int>(fit.animation));
    api.item_set_list(api.context, editor.straps, static_cast<int>(fit.straps));
    api.item_set_list(api.context, editor.mount, mountIndex(fit.bone));
    for (const auto& axis : axes) api.item_set_int(api.context, axis.handle, fit.axes[axis.index]);
    editor.syncing = false;
    editor.menu->preview(fit, GetTickCount64());
}

void KEROSENE_CALL save(void*) {
    if (!editor.menu) return;
    const bool saved = editor.menu->saveFit();
    editor.api->notify(editor.api->context, saved ? "Fit saved to Daypack.ini" : "Cannot save Daypack.ini. Check folder permissions");
}

void KEROSENE_CALL revert(void*) {
    if (editor.menu) sync(editor.menu->savedFit());
}

void KEROSENE_CALL reset(void*) {
    if (!editor.menu) return;
    Style defaults{};
    defaults.choose(editor.menu->fit().model);
    defaults.animation = editor.menu->fit().animation;
    defaults.straps = editor.menu->fit().straps;
    sync(defaults);
}

void KEROSENE_CALL status(void*, char* out, uint32_t size) {
    if (!editor.menu || !out || !size) return;
    const bool dirty = !(editor.menu->savedFit() == editor.menu->fit());
    std::snprintf(out, size, "%s%s", editor.menu->fitStatus(), dirty ? " *" : "");
}

} // namespace

bool registerFitEditor(const KeroseneApiV1* api, KeroMenu root, Menu& menu) {
    editor = {api, &menu};
    void* ctx = api->context;
    const auto page = api->menu_create(ctx, "Backpack fit");
    if (!page || !api->add_link(ctx, root, "Backpack fit",
        "Preview the model, position and rotation on foot. Save fit to keep your changes.", page)) return false;
    const Style& fit = menu.fit();
    const int anchor = mountIndex(fit.bone);
    if (anchor == 3) editor.custom = fit.bone;
    editor.model = api->add_list(ctx, page, "Model", "Choose Rucksack for carry animations. Backpacks A and B are static.",
                                 models, 3, fit.model - 1, modelChanged, nullptr);
    editor.mount = api->add_list(ctx, page, "Attachment",
        "Root gives a repeatable fit. Reset fit restores the current model's default position and angles.",
        mounts, anchor == 3 ? 4u : 3u, anchor, mountChanged, nullptr);
    editor.straps = api->add_list(ctx, page, "Straps",
        "Try a temporary outfit layer on foot. WS05 uses the fixed straps. Regular lets clothing choose the shape. On bag removes this layer.",
        strapModes, 3, static_cast<int>(fit.straps), strapsChanged, nullptr);
    editor.animation = api->add_list(ctx, page, "Animations",
        "Steady carry moves the rucksack with the character. Native pair also plays the prop clip and can distort the bag.",
        animationModes, 4, static_cast<int>(fit.animation), animationChanged, nullptr);
    if (!editor.model || !editor.mount || !editor.animation || !editor.straps ||
        !api->add_info(ctx, page, "Preview", "An asterisk means unsaved edits. Put down stash bags and stand on foot to preview.",
                       status, nullptr)) return false;

    for (auto& axis : axes) {
        const int limit = Style::limit(axis.index);
        axis.handle = api->add_int(ctx, page, axis.label, axis.help, fit.axes[axis.index], -limit, limit, 1,
                                   axis.index < 3 ? "%d cm" : "%d deg", adjust, &axis);
        if (!axis.handle) return false;
    }
    return api->add_action(ctx, page, "Save fit", "Keep this model, fit and animation setting for both characters.", save, nullptr) &&
           api->add_action(ctx, page, "Revert", "Discard unsaved edits and return to the last saved fit.", revert, nullptr) &&
           api->add_action(ctx, page, "Reset fit", "Restore Root and the current model's position and rotation. Rucksack uses +1 degree of yaw.",
                           reset, nullptr);
}

void forgetFitEditor() { editor = {}; }

} // namespace dp
