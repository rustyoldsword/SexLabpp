#pragma once
// Dwemer: menu — the SKSE Menu Framework section "SexLab P++": page registration, open/closed tracking, the
// "SexLab is ready" gate, key capture and the game's text input while a field is focused.
#include "Menu/HotkeyRules.h"
#include "Menu/TextInputGuard.h"
#include "SKSEMenuFramework.h"

namespace Menu
{
    class MenuShell
    {
    public:
        static MenuShell& GetSingleton();

        // kPostLoad. False (MCM stays) when SMF is missing or too old for AddSectionItem.
        bool Register();

        bool Active() const { return _active; }  // pages registered with SMF
        bool Ready() const { return _ready.load(); }  // SexLabFramework is in state "Enabled"
        bool Open() const;                            // one of our pages drawn in the last 500 ms

        // Render thread, once a frame at the start of a page: open tracking, theme, ready poll, capture poll.
        void PageDrawn(int a_page);
        // kPreLoadGame / kNewGame: SexLab of the coming session is not set up yet.
        // Also drops Papyrus actions waiting for the close (the expression test): they belong to the old session.
        void ResetForLoad();
        // Render thread, end of the frame: the game gets text input while any field was active this frame.
        void EndFrame();
        void NoteTextInput(bool a_active) { _textActiveThisFrame = _textActiveThisFrame || a_active; }
        int CurrentPage() const { return _page; }

        // Key capture: the next key pressed (input callback or keyboard poll) becomes the value of a_setting.
        void BeginCapture(std::string_view a_setting);
        void CancelCapture();
        bool Capturing(std::string_view a_setting);
        std::optional<std::int32_t> TakeCaptured(std::string_view a_setting);  // captured code, once

        MenuShell(const MenuShell&) = delete;
        MenuShell& operator=(const MenuShell&) = delete;

    private:
        MenuShell();

        void Closed();  // open -> closed edge: no capture, no text input, save, SexLabConfigClose
        void SetTextInput(bool a_on);
        void PollKeyboard();
        void FeedKey(std::int32_t a_code, bool a_down);  // _captureLock held

        static bool __stdcall OnInput(RE::InputEvent* a_event);
        static void __stdcall OnEvent(SKSEMenuFramework::Model::EventType a_type);

        bool _active{ false };
        std::atomic_bool _ready{ false };
        std::atomic_bool _readyQueued{ false };
        std::uint64_t _lastReadyPollMs{ 0 };  // render thread
        std::atomic<std::uint64_t> _lastDrawMs{ 0 };
        std::atomic_bool _open{ false };
        std::atomic_bool _resetQuestions{ false };
        int _page{ -1 };  // render thread

        std::mutex _captureLock;
        KeyCapture _capture;
        std::optional<std::pair<std::string, std::int32_t>> _captured;
        std::array<bool, 256> _keysBefore{};

        std::mutex _textLock;
        TextInputGuard _text;
        bool _textActiveThisFrame{ false };  // render thread
    };

    // Page header: icon, title, search over every page, "Reset page" (Yes/No) when a_hasReset.
    void PageHeader(int a_page, const char* a_icon, const char* a_title, bool a_hasReset);

    // Requirement rows of the MCM's System Requirements (name, found).
    std::span<const std::pair<const char*, bool>> Requirements();
}
