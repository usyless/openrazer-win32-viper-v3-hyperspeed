#include <v3_hyperspeed/hid_device.hpp>
#include <v3_hyperspeed/razer_protocol.hpp>
#include <v3_hyperspeed/remapper.hpp>
#include <v3_hyperspeed/settings.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <print>

#define V3_CHECK(cond)                                                                             \
    do {                                                                                           \
        const bool v3_check_ok_ = static_cast<bool>(cond);                                         \
        if (!v3_check_ok_) {                                                                       \
            std::println(stderr, "Test check failed at {}:{} -> {}", __FILE__, __LINE__, #cond); \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

namespace {

int test_startup_logic() {
    using namespace v3_hyperspeed;
    using namespace std::string_view_literals;

    V3_CHECK(is_startup_approved_bytes({}));
    const std::array<uint8_t, 12> enabled_default{0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    const std::array<uint8_t, 12> enabled_alt{0x06, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    const std::array<uint8_t, 12> enabled_zero{0x00, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    V3_CHECK(is_startup_approved_bytes(enabled_default));
    V3_CHECK(is_startup_approved_bytes(enabled_alt));
    V3_CHECK(is_startup_approved_bytes(enabled_zero));

    const std::array<uint8_t, 12> disabled_user{0x03, 0, 0, 0, 0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc, 0xde, 0x01};
    const std::array<uint8_t, 12> disabled_one{0x01, 0, 0, 0, 0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc, 0xde, 0x01};
    const std::array<uint8_t, 12> disabled_seven{0x07, 0, 0, 0, 0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc, 0xde, 0x01};
    V3_CHECK(!is_startup_approved_bytes(disabled_user));
    V3_CHECK(!is_startup_approved_bytes(disabled_one));
    V3_CHECK(!is_startup_approved_bytes(disabled_seven));

    const auto quoted = extract_startup_command_exe(L"\"C:\\Program Files\\v3-hyperspeed\\v3-hyperspeed.exe\"");
    V3_CHECK(quoted.primary == L"C:\\Program Files\\v3-hyperspeed\\v3-hyperspeed.exe");
    V3_CHECK(quoted.fallback.empty());

    const auto quoted_args = extract_startup_command_exe(L"  \"C:\\Program Files\\v3-hyperspeed\\v3-hyperspeed.exe\" --tray  ");
    V3_CHECK(quoted_args.primary == L"C:\\Program Files\\v3-hyperspeed\\v3-hyperspeed.exe");
    V3_CHECK(quoted_args.fallback.empty());

    const auto unquoted = extract_startup_command_exe(L"C:\\Apps\\v3-hyperspeed.exe");
    V3_CHECK(unquoted.primary == L"C:\\Apps\\v3-hyperspeed.exe");
    V3_CHECK(unquoted.fallback.empty());

    const auto unquoted_with_args = extract_startup_command_exe(L"C:\\Apps\\v3-hyperspeed.exe --tray");
    V3_CHECK(unquoted_with_args.primary == L"C:\\Apps\\v3-hyperspeed.exe --tray");
    V3_CHECK(unquoted_with_args.fallback == L"C:\\Apps\\v3-hyperspeed.exe");

    const std::wstring_view with_nul = L"\"C:\\Apps\\v3-hyperspeed.exe\"\0trailing"sv;
    const auto nul_res = extract_startup_command_exe(with_nul);
    V3_CHECK(nul_res.primary == L"C:\\Apps\\v3-hyperspeed.exe");
    V3_CHECK(nul_res.fallback.empty());

    V3_CHECK(extract_startup_command_exe(L"").primary.empty());
    V3_CHECK(extract_startup_command_exe(L"   \t\r\n ").primary.empty());
    V3_CHECK(extract_startup_command_exe(L"\"\"").primary.empty());
    V3_CHECK(extract_startup_command_exe(L"\"C:\\Apps\\v3-hyperspeed.exe").primary.empty());
    return 0;
}

int test_dpi_stages_protocol() {
    using namespace v3_hyperspeed::protocol;

    const std::array<DpiStage, 3> stages = {{
        {.x = 400, .y = 400},
        {.x = 800, .y = 800},
        {.x = 1600, .y = 3200},
    },};
    const auto req = make_set_dpi_stages(stages, 2);
    V3_CHECK(req.transaction_id == VIPER_V3_HYPERSPEED_TX_ID);
    V3_CHECK(req.command_class == 0x04);
    V3_CHECK(req.command_id == 0x06);
    V3_CHECK(req.data_size == 0x26);
    V3_CHECK(req.arguments[0] == static_cast<uint8_t>(VarStore::VarStore));
    V3_CHECK(req.arguments[1] == 2); // active_stage (1-based)
    V3_CHECK(req.arguments[2] == 3); // stage count
    // Stage 0: 400 = 0x0190
    V3_CHECK(req.arguments[3] == 0);
    V3_CHECK(req.arguments[4] == 0x01 && req.arguments[5] == 0x90);
    V3_CHECK(req.arguments[6] == 0x01 && req.arguments[7] == 0x90);
    // Stage 1: 800 = 0x0320
    V3_CHECK(req.arguments[10] == 1);
    V3_CHECK(req.arguments[11] == 0x03 && req.arguments[12] == 0x20);
    // Stage 2: 1600 = 0x0640, 3200 = 0x0C80
    V3_CHECK(req.arguments[17] == 2);
    V3_CHECK(req.arguments[18] == 0x06 && req.arguments[19] == 0x40);
    V3_CHECK(req.arguments[20] == 0x0C && req.arguments[21] == 0x80);

    // Round-trip parsing of a get_dpi_stages response
    RazerReport resp = make_get_dpi_stages();
    resp.status = static_cast<uint8_t>(Status::Successful);
    resp.arguments = req.arguments;
    const auto parsed = parse_dpi_stages_response(resp);
    V3_CHECK(parsed.has_value());
    V3_CHECK(parsed->active_stage == 2);
    V3_CHECK(parsed->count == 3);
    V3_CHECK(parsed->stages[0] == (DpiStage{.x = 400, .y = 400}));
    V3_CHECK(parsed->stages[1] == (DpiStage{.x = 800, .y = 800}));
    V3_CHECK(parsed->stages[2] == (DpiStage{.x = 1600, .y = 3200}));

    // Malformed response should return nullopt
    RazerReport bad = resp;
    bad.arguments[2] = 0;
    V3_CHECK(!parse_dpi_stages_response(bad).has_value());
    return 0;
}

int test_audit_regressions() {
    using namespace v3_hyperspeed;
    using namespace v3_hyperspeed::protocol;

    const auto req = make_get_dpi_xy();
    auto bad_resp = req;
    bad_resp.data_size = static_cast<uint8_t>(ARGUMENT_SIZE + 1);
    V3_CHECK(!response_matches(req, bad_resp));

    Settings s{};
    s.dpi_stages = {400, 800, 1200, 1600, 2400, 3200, 6400};
    s.buttons.x1.kind = "key";
    s.buttons.x1.vk = 0x1234;
    s.buttons.x1.mods = 0xFFFFu;
    sanitize_settings(s);
    V3_CHECK(s.dpi_stages.size() == MAX_DPI_STAGES);
    V3_CHECK(s.buttons.x1.vk == 0);
    V3_CHECK(s.buttons.x1.mods == (MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_WIN));

    HidCollectionInfo col{};
    V3_CHECK(col.path_view().empty());
    V3_CHECK(col.c_str()[0] == L'\0');
    col.path.assign(L"\\\\?\\hid#vid_1532&pid_00b8&mi_00#test");
    const HidCollectionInfo col_copy = col;
    V3_CHECK(col_copy.path_view() == L"\\\\?\\hid#vid_1532&pid_00b8&mi_00#test");

    ButtonRemapper remapper;
    V3_CHECK(remapper.dispatch_event(ButtonId::Count, true) == 0);
    V3_CHECK(remapper.dispatch_event(ButtonId::Middle, false) == 0);
    return 0;
}

} // namespace

int main() try {
    using namespace v3_hyperspeed;
    using namespace v3_hyperspeed::protocol;

    // 1. Poll rate encoding / decoding
    V3_CHECK(encode_poll_rate(1000) == 0x01);
    V3_CHECK(encode_poll_rate(500) == 0x02);
    V3_CHECK(encode_poll_rate(125) == 0x08);
    V3_CHECK(decode_poll_rate(0x01) == 1000);
    V3_CHECK(decode_poll_rate(0x02) == 500);
    V3_CHECK(decode_poll_rate(0x08) == 125);
    V3_CHECK(!decode_poll_rate(0x04).has_value());

    // 2. Polling rate report & CRC
    {
        const auto req = make_set_polling_rate(1000);
        const auto buf = pack_feature_report(req);
        V3_CHECK(buf.size() == 91);
        V3_CHECK(buf[0] == 0x00); // Report ID 0
        V3_CHECK(buf[1] == 0x00); // status
        V3_CHECK(buf[2] == 0x1F); // Viper V3 HyperSpeed transaction_id
        V3_CHECK(buf[6] == 0x01); // data_size
        V3_CHECK(buf[7] == 0x00); // command_class
        V3_CHECK(buf[8] == 0x05); // command_id (set polling rate)
        V3_CHECK(buf[9] == 0x01); // arg0 = 1000 Hz
        // CRC = XOR of report bytes [2..87] => buf bytes [3..88]
        uint8_t expected_crc = 0;
        for (size_t i = 3; i < 89; ++i) expected_crc ^= buf[i];
        V3_CHECK(buf[89] == expected_crc);
        V3_CHECK(expected_crc == (0x01u ^ 0x00u ^ 0x05u ^ 0x01u));

        const auto unpacked = unpack_feature_report(buf);
        V3_CHECK(response_matches(req, unpacked));
        V3_CHECK(unpacked.arguments[0] == 0x01);
    }

    // 3. DPI report & clamping (100..30000)
    {
        V3_CHECK(clamp_dpi(50) == 100);
        V3_CHECK(clamp_dpi(26000) == 26000);
        V3_CHECK(clamp_dpi(40000) == 30000);
        const auto req = make_set_dpi_xy(1600, 800);
        const auto buf = pack_feature_report(req);
        V3_CHECK(buf[2] == 0x1F);
        V3_CHECK(buf[6] == 0x07); // data_size
        V3_CHECK(buf[7] == 0x04); // command_class
        V3_CHECK(buf[8] == 0x05); // command_id
        V3_CHECK(buf[9] == 0x01); // VARSTORE
        V3_CHECK(buf[10] == 0x06 && buf[11] == 0x40); // 1600 = 0x0640
        V3_CHECK(buf[12] == 0x03 && buf[13] == 0x20); // 800  = 0x0320
    }

    // 4. Device mode report (get=0x1F, set=0xFF matching OpenRazer)
    {
        const auto get_mode = make_get_device_mode();
        V3_CHECK(get_mode.transaction_id == 0x1F);
        V3_CHECK(get_mode.command_class == 0x00 && get_mode.command_id == 0x84 && get_mode.data_size == 0x02);

        const auto drv = make_set_device_mode(DeviceMode::Driver);
        V3_CHECK(drv.transaction_id == 0xFF);
        V3_CHECK(drv.command_class == 0x00 && drv.command_id == 0x04 && drv.data_size == 0x02);
        V3_CHECK(drv.arguments[0] == 0x03 && drv.arguments[1] == 0x00);

        const auto norm = make_set_device_mode(DeviceMode::Normal);
        V3_CHECK(norm.transaction_id == 0xFF);
        V3_CHECK(norm.arguments[0] == 0x00 && norm.arguments[1] == 0x00);
    }

    // 5. Settings JSON round-trip & sanitization
    {
        Settings s{};
        s.polling_rate = 999; // invalid -> should sanitize to 1000
        s.dpi_x = 50000;      // clamps to 30000
        s.link_xy = true;
        s.dpi_stages = {3200, 800, 800, 400};
        s.buttons.x1.kind = "key";
        s.buttons.x1.vk = VK_MEDIA_PLAY_PAUSE;
        s.buttons.x1.mods = MOD_CONTROL;
        sanitize_settings(s);
        V3_CHECK(s.polling_rate == 1000);
        V3_CHECK(s.dpi_x == 30000 && s.dpi_y == 30000);
        V3_CHECK((s.dpi_stages == std::vector<uint16_t>{400, 800, 3200}));
        V3_CHECK(!any_driver_mode_needed(s));
        V3_CHECK(any_mouse_hook_needed(s));

        s.buttons.dpi.kind = "dpi_up";
        V3_CHECK(any_driver_mode_needed(s));

        const auto json = glz::write<JSON_WRITE>(s);
        V3_CHECK(json.has_value());
        Settings roundtrip{};
        const auto err = glz::read<JSON_READ>(roundtrip, *json);
        V3_CHECK(!err);
        V3_CHECK(roundtrip.polling_rate == 1000);
        V3_CHECK(roundtrip.dpi_x == 30000);
        V3_CHECK(roundtrip.buttons.x1.vk == VK_MEDIA_PLAY_PAUSE);
        V3_CHECK(roundtrip.buttons.x1.mods == MOD_CONTROL);
        V3_CHECK(roundtrip.buttons.dpi.kind == "dpi_up");
    }

    // 6. Windows startup registry round-trip (only mutate if not already enabled)
    if (!is_startup_enabled()) {
        V3_CHECK(set_startup_enabled(true));
        V3_CHECK(is_startup_enabled());
        V3_CHECK(set_startup_enabled(false));
        V3_CHECK(!is_startup_enabled());
    }

    // 7. Zero-allocation helpers & shared usylibpp utilities
    {
        V3_CHECK(contains_ascii_icase(L"\\\\?\\HID#VID_1532&PID_00B8&MI_00", L"vid_1532"));
        V3_CHECK(contains_ascii_icase(L"\\\\?\\hid#vid_1532&pid_00b8&mi_00", L"PID_00B8"));
        V3_CHECK(!contains_ascii_icase(L"\\\\?\\HID#VID_1532&PID_005C", L"pid_00b8"));

        V3_CHECK(format_vk_label(MOD_CONTROL | MOD_SHIFT, VK_F5) == L"Ctrl+Shift+F5");
        V3_CHECK(format_vk_label(0, 0) == L"(None)");
        V3_CHECK(!exe_path().empty());
    }

    // 8. Onboard DPI stages, startup logic, and audit regressions
    if (test_dpi_stages_protocol() != 0) return 1;
    if (test_startup_logic() != 0) return 1;
    if (test_audit_regressions() != 0) return 1;

    std::println("All protocol & settings tests passed.");
    return 0;
} catch (...) {
    std::fputs("Test failed with unexpected exception.\n", stderr);
    return 1;
}
