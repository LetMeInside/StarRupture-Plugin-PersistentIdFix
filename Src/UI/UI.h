#ifdef MODLOADER_CLIENT_BUILD

#pragma once

#include <cstdint>

struct IPluginSelf;
struct IModLoaderImGui;

namespace PersistentIdFixUI
{
    // Owns the Client-only modal that reports a definite source-certification failure.
    class CertificationFailureWarning
    {
    public:
        // Registers a hidden, non-interactive widget that hosts the failure modal.
        static void Initialize();

        // Unregisters the warning widget and releases any modal input capture.
        static void Shutdown();

        // Publishes the current authoritative generation and its terminal certification result.
        static void Update(std::uint64_t generation, bool certificationFailed);

    private:
        // Renders the modal using only the synchronized scalar warning state.
        static void Render(::IModLoaderImGui* ui);

        // Closes a visible modal when its generation is no longer current.
        static bool CloseForEndedGeneration(
            ::IModLoaderImGui* ui,
            std::uint64_t generation);

        // Opens a pending warning unless a stale popup closed this frame.
        static void OpenPending(
            ::IModLoaderImGui* ui,
            std::uint64_t generation,
            std::uint64_t pendingGeneration,
            bool closedStalePopup);

        // Draws the active modal and processes its dismissal button.
        static void RenderPopup(::IModLoaderImGui* ui, std::uint64_t generation);

        // Releases the input-capture token held while the modal is open.
        static void ReleaseInputCapture();

        // Marks a displayed generation as dismissed so later ticks cannot reopen it.
        static void Dismiss(std::uint64_t generation);
    };

    bool Initialize(IPluginSelf* self);

    void Shutdown();

    void Show();

    void Hide();

    bool IsVisible();
}

#endif // MODLOADER_CLIENT_BUILD
