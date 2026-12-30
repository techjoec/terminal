// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.

#pragma once

#include "VtInputThread.hpp"
#include "PtySignalInputThread.hpp"

class ConsoleArguments;

namespace Microsoft::Console::VirtualTerminal
{
    enum class DeviceAttribute : uint64_t;

    class VtIo
    {
    public:
        // A cursor position we've asked the terminal for. After a resize it also tells us
        // which row of the terminal our text is on (see SCREEN_INFORMATION::ApplyConptyResize).
        struct CursorRequest
        {
            SCREEN_INFORMATION* screen = nullptr;
            uint32_t resizeCount = 0;
            til::CoordType column = 0;
            int64_t row = 0;
        };

        struct Writer
        {
            Writer() = default;
            Writer(VtIo* io) noexcept;

            ~Writer() noexcept;

            Writer(const Writer&) = delete;
            Writer& operator=(const Writer&) = delete;
            Writer(Writer&& other) = delete;
            Writer& operator=(Writer&& other) = delete;

            explicit operator bool() const noexcept;

            void Submit();

            void BackupCursor() const;
            void WriteUTF8(std::string_view str) const;
            void WriteUTF16(std::wstring_view str) const;
            void WriteUTF16TranslateCRLF(std::wstring_view str) const;
            void WriteUTF16StripControlChars(std::wstring_view str) const;
            void WriteUCS2(wchar_t ch) const;
            void WriteCUP(til::point position) const;
            void WriteDECTCEM(bool enabled) const;
            void WriteSGR1006(bool enabled) const;
            void WriteDECAWM(bool enabled) const;
            void WriteASB(bool enabled) const;
            bool WriteDSRCPR(const CursorRequest& request = {}) const;
            void WriteWindowVisibility(bool visible) const;
            void WriteWindowTitle(std::wstring_view title) const;
            void WriteAttributes(const TextAttribute& attributes) const;
            void WriteInfos(til::point target, std::span<const CHAR_INFO> infos, bool eraseTrailingBlanks = false) const;
            void WriteSoftWraps(SCREEN_INFORMATION& screenInfo, std::span<const til::CoordType> rows) const;
            void WriteScreenInfo(SCREEN_INFORMATION& newContext, til::size oldSize) const;

        private:
            VtIo* _io = nullptr;
        };

        friend struct Writer;

        static void FormatAttributes(std::string& target, const TextAttribute& attributes);
        static void FormatAttributes(std::wstring& target, const TextAttribute& attributes);
        static wchar_t SanitizeUCS2(wchar_t ch);

        [[nodiscard]] HRESULT Initialize(const ConsoleArguments* const pArgs);
        bool IsUsingVt() const;
        [[nodiscard]] HRESULT StartIfNeeded();
        void Shutdown() noexcept;

        void SetDeviceAttributes(til::enumset<DeviceAttribute, uint64_t> attributes) noexcept;
        til::enumset<DeviceAttribute, uint64_t> GetDeviceAttributes() const noexcept;
        void SendCloseEvent();
        void CreatePseudoWindow();

        // The primary screen is the one the terminal shows on its main screen.
        // All others are shown on its alternate screen.
        void SetPrimaryScreen(SCREEN_INFORMATION* screen) noexcept;
        SCREEN_INFORMATION* GetPrimaryScreen() const noexcept;
        void ForgetScreen(const SCREEN_INFORMATION* screen) noexcept;
        std::optional<CursorRequest> PopCursorRequest();
        bool HasCursorRequests() const noexcept;
        void SetTerminalOnAlt(bool onAlt) noexcept;
        void ExpectCursorPositionReportForApplication() const noexcept;
        void ExpectSizeReport() const noexcept;

    private:
        enum class State : uint8_t
        {
            Uninitialized,
            Initialized,
            Starting,
            StartupFailed,
            Running,
        };

        [[nodiscard]] HRESULT _Initialize(const HANDLE InHandle, const HANDLE OutHandle, _In_opt_ const HANDLE SignalHandle);

        void _uncork();
        void _flushNow();

        // After CreateIoHandlers is called, these will be invalid.
        wil::unique_hfile _hInput;
        wil::unique_hfile _hOutput;
        // After Initialize is called, this will be invalid.
        wil::unique_hfile _hSignal;

        std::unique_ptr<Microsoft::Console::VtInputThread> _pVtInputThread;
        std::unique_ptr<Microsoft::Console::PtySignalInputThread> _pPtySignalInputThread;
        til::enumset<DeviceAttribute, uint64_t> _deviceAttributes;

        // We use two buffers: A front and a back buffer. The front buffer is the one we're currently
        // sending to the terminal (it's being "presented" = it's on the "front" & "visible").
        // The back buffer is the one we're concurrently writing to.
        std::string _front;
        std::string _back;
        OVERLAPPED* _overlapped = nullptr;
        OVERLAPPED _overlappedBuf{};
        wil::unique_event _overlappedEvent;
        bool _overlappedPending = false;
        bool _writerRestoreCursor = false;
        bool _writerTainted = false;

        SCREEN_INFORMATION* _primaryScreen = nullptr;
        // Whether the terminal is on its alternate screen right now, and whether the primary screen isn't the one that's shown.
        bool _terminalOnAlt = false;
        bool _primaryHidden = false;
        std::deque<CursorRequest> _cursorRequests;

        State _state = State::Uninitialized;
        bool _lookingForCursorPosition = false;
        bool _closeEventSent = false;
        int _corked = 0;

#ifdef UNIT_TESTING
        friend class VtIoTests;
#endif
    };
}
