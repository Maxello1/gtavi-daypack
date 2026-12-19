#pragma once

#include "kerosene_addon.h"
#include <cassert>
#include <map>
#include <string>

namespace fitSim {
struct Row {
    KeroItem handle{};
    int value{};
    int low{}, high{};
    KeroIntFn changed{};
    void* user{};
};
inline std::map<std::string, Row> rows;
inline std::map<std::string, KeroActionFn> actions;
inline KeroTextFn status{};
inline bool linked{};
inline std::string notice;
inline KeroItem add(const char* label, int value, int lo, int hi, KeroIntFn fn, void* user) {
    assert(value >= lo && value <= hi && fn);
    const auto handle = static_cast<KeroItem>(rows.size() + 10);
    rows[label] = Row{handle, value, lo, hi, fn, user};
    return handle;
}
inline void change(const char* label, int value) {
    Row& row = rows.at(label);
    assert(value >= row.low && value <= row.high);
    row.value = value;
    row.changed(row.user, value);
}
inline std::string preview() {
    char text[64]{};
    assert(status);
    status(nullptr, text, sizeof text);
    return text;
}
inline void bind(KeroseneApiV1& api) {
    rows.clear();
    actions.clear();
    notice.clear();
    linked = false;
    status = nullptr;
    api.menu_create = [](void*, const char* title) -> KeroMenu {
        if (!std::strcmp(title, "Daypack")) return 1;
        assert(!std::strcmp(title, "Backpack fit"));
        return 2;
    };
    api.add_link = [](void*, KeroMenu page, const char* name, const char*, KeroMenu target) -> KeroItem {
        linked = page == 1 && target == 2 && !std::strcmp(name, "Backpack fit");
        return 3;
    };
    api.add_action = [](void*, KeroMenu, const char* name, const char*, KeroActionFn fn, void*) -> KeroItem {
        actions[name] = fn;
        return static_cast<KeroItem>(30 + actions.size());
    };
    api.add_info = [](void*, KeroMenu page, const char*, const char*, KeroTextFn fn, void*) -> KeroItem {
        assert(page == 2);
        status = fn;
        return 4;
    };
    api.add_list = [](void*, KeroMenu page, const char* label, const char*, const char* const* names, uint32_t count,
                      int32_t initial, KeroIntFn fn, void* user) -> KeroItem {
        assert(page == 2 && count >= 3 && names[count - 1]);
        return add(label, initial, 0, static_cast<int>(count) - 1, fn, user);
    };
    api.add_int = [](void*, KeroMenu page, const char* label, const char*, int32_t initial, int32_t lo, int32_t hi,
                     int32_t step, const char*, KeroIntFn fn, void* user) -> KeroItem {
        assert(page == 2 && step == 1);
        return add(label, initial, lo, hi, fn, user);
    };
    api.item_set_int = api.item_set_list = [](void*, KeroItem id, int32_t value) -> int32_t {
        for (auto& pair : rows) {
            Row& row = pair.second;
            if (row.handle == id) {
                assert(value >= row.low && value <= row.high);
                row.value = value;
                return KEROSENE_OK;
            }
        }
        return KEROSENE_BAD_HANDLE;
    };
    api.notify = [](void*, const char* msg) { notice = msg; };
}
} // namespace fitSim
