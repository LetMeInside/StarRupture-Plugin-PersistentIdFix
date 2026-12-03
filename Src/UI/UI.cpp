#ifdef MODLOADER_CLIENT_BUILD

#include "UI.h"
#include "Config/Config.h"
#include "Network/Network.h"
#include "PersistentId/PersistentIdSystem.h"
#include "Stats/Stats.h"
#include "plugin.h"
#include "plugin_helpers.h"


#include <atomic>
#include <cstdint>
#include <cstdio>
#include <mutex>

namespace
{
	WidgetHandle g_widget = nullptr;
	std::atomic_bool g_visible{ false };
	bool g_keybindRegistered = false;

	PluginWindowHints g_hints = {};
	WidgetHandle g_warningWidget = nullptr;
	PluginWindowHints g_warningHints = {};
	std::mutex g_warningMutex;
	std::uint64_t g_warningGeneration = 0;
	std::uint64_t g_reportedWarningGeneration = 0;
	std::uint64_t g_pendingWarningGeneration = 0;
	std::uint64_t g_openWarningGeneration = 0;
	void* g_warningInputCapture = nullptr;
	bool g_warningPopupOpen = false;

	constexpr float kWindowWidth = 270.0f;
	constexpr float kWindowHeight = 180.0f;

	/*
	 * No NoMove: the user can move the window when the ModLoader UI/cursor
	 * is available.
	 *
	 * No NoSavedSettings: ImGui can retain the user's window position.
	 */
	constexpr int kWindowFlags =
		PluginWindowFlags_NoResize |
		PluginWindowFlags_NoScrollbar;

	void UpdateHints()
	{
		g_hints.width = kWindowWidth;
		g_hints.height = kWindowHeight;

		/*
		 * Let ImGui place the widget on first use and retain the user's
		 * subsequent position.
		 */
		g_hints.pos_x = -1.0f;
		g_hints.pos_y = -1.0f;

		g_hints.pivot_x = 0.0f;
		g_hints.pivot_y = 0.0f;

		g_hints.size_cond = 0;
		g_hints.pos_cond = 1;

		g_hints.extra_window_flags = kWindowFlags;
	}

	const char* GetSessionName(
		EPluginNetMode netMode)
	{
		switch (netMode)
		{
		case EPluginNetMode::Standalone:
			return "Solo";

		case EPluginNetMode::ListenServer:
			return "Local Multiplayer";

		case EPluginNetMode::DedicatedServer:
			return "Dedicated Server";

		case EPluginNetMode::Client:
			return "Remote Multiplayer";

		default:
			return "Unknown";
		}
	}

	void Render(
		IModLoaderImGui* ui)
	{
		if (ui == nullptr)
		{
			return;
		}

		if (!g_visible)
		{
			return;
		}

		/*
		 * Use a semi-transparent standard ImGui window background.
		 *
		 * The normal window background and border remain enabled because
		 * NoBackground is no longer part of kWindowFlags.
		 */
		ui->SetNextWindowBgAlpha(0.80f);

		if (g_self == nullptr ||
			g_self->hooks == nullptr ||
			g_self->hooks->NetMode == nullptr ||
			g_self->hooks->NetMode->GetNetMode == nullptr)
		{
			ui->Text(
				"Game Session: Unknown");

			return;
		}

		const EPluginNetMode localNetMode =
			g_self->hooks->NetMode->GetNetMode();

		/*
		 * A client has no local PersistentIdFix statistics subsystem.
		 *
		 * Its statistics therefore come entirely from the remote authority.
		 */
		if (localNetMode == EPluginNetMode::Client)
		{
			const PersistentIdFixNetwork::RemoteDisplayState remoteState =
				PersistentIdFixNetwork::GetRemoteDisplayState();

			ui->Text(
				"Remote Session:");

			ui->SameLine(
				0.0f,
				8.0f);

			if (remoteState.hasData)
			{
				ui->Text(
					GetSessionName(
						remoteState.snapshot.netMode));

				char line[128];

				std::snprintf(
					line,
					sizeof(line),
					"Total Entities: %u",
					remoteState.snapshot.totalEntities);

				ui->Text(line);

				std::snprintf(
					line,
					sizeof(line),
					"ID Counter value: %u",
					remoteState.snapshot.idCounterValue);

				ui->Text(line);

				std::snprintf(
					line,
					sizeof(line),
					"Remaining ID count: %llu",
					static_cast<unsigned long long>(
						remoteState.snapshot.remainingIDCount));

				ui->Text(line);

				std::snprintf(
					line,
					sizeof(line),
					"Reusable ID count: %llu",
					static_cast<unsigned long long>(
						remoteState.snapshot.reusableIDCount));

				ui->Text(line);

				std::snprintf(
					line,
					sizeof(line),
					"Reusable ID ranges: %llu",
					static_cast<unsigned long long>(
						remoteState.snapshot.reusableIDRanges));

				ui->Text(line);

				if (remoteState.snapshot.issuedIDsPerMinuteAvailable)
				{
					const int issuedIDsPerMinute =
						static_cast<int>(
							remoteState.snapshot.issuedIDsPerMinute + 0.5);

					std::snprintf(
						line,
						sizeof(line),
						"Issued IDs per minute: %d",
						issuedIDsPerMinute);

					ui->Text(line);
				}
				else
				{
					ui->Text(
						"Issued IDs per minute: ...");
				}

				return;
			}

			ui->Text(
				"Waiting for remote PersistentIdFix...");

			if (remoteState.missingPlugin)
			{
				ui->Text(
					"The remote host does not have PersistentIdFix installed");
			}

			return;
		}

		/*
		 * Standalone and listen-server sessions use the local statistics.
		 */
		const PersistentIdFixStats::Snapshot snapshot =
			PersistentIdFixStats::GetSnapshot();

		char line[128];

		ui->Text(
			"Local Session:");

		ui->SameLine(
			0.0f,
			8.0f);

		ui->Text(
			GetSessionName(
				snapshot.netMode));

		std::snprintf(
			line,
			sizeof(line),
			"Total Entities: %u",
			snapshot.totalEntities);

		ui->Text(line);

		std::snprintf(
			line,
			sizeof(line),
			"ID Counter value: %u",
			snapshot.idCounterValue);

		ui->Text(line);

		std::snprintf(
			line,
			sizeof(line),
			"Remaining ID count: %llu",
			static_cast<unsigned long long>(
				snapshot.remainingIDCount));

		ui->Text(line);

		std::snprintf(
			line,
			sizeof(line),
			"Reusable ID count: %llu",
			static_cast<unsigned long long>(
				snapshot.reusableIDCount));

		ui->Text(line);

		std::snprintf(
			line,
			sizeof(line),
			"Reusable ID ranges: %llu",
			static_cast<unsigned long long>(
				snapshot.reusableIDRanges));

		ui->Text(line);

		if (snapshot.issuedIDsPerMinuteAvailable)
		{
			const int issuedIDsPerMinute =
				static_cast<int>(
					snapshot.issuedIDsPerMinute + 0.5);

			std::snprintf(
				line,
				sizeof(line),
				"Issued IDs per minute: %d",
				issuedIDsPerMinute);

			ui->Text(line);
		}
		else
		{
			ui->Text(
				"Issued IDs per minute: ...");
		}
	}

	void OnUIToggleKeyPressed(
		EModKey key,
		EModKeyEvent event)
	{
		(void)key;
		(void)event;

		if (g_visible)
		{
			PersistentIdFixUI::Hide();
		}
		else
		{
			PersistentIdFixUI::Show();
		}
	}

	bool RegisterUIToggleKeybind()
	{
		if (g_keybindRegistered)
			return true;

		if (g_self == nullptr ||
			g_self->hooks == nullptr ||
			g_self->hooks->Input == nullptr)
		{
			LOG_ERROR(
				"PersistentIdFix: UI toggle key registration failed: "
				"input interface is unavailable");

			return false;
		}

		const char* toggleKey =
			PersistentIdFixConfig::GetUIToggleKey();

		if (toggleKey == nullptr ||
			toggleKey[0] == '\0')
		{
			LOG_ERROR(
				"PersistentIdFix: UI toggle key registration failed: "
				"configured key is empty");

			return false;
		}

		g_self->hooks->Input->RegisterKeybindByName(
			toggleKey,
			EModKeyEvent::Pressed,
			&OnUIToggleKeyPressed);

		g_keybindRegistered = true;

		return true;
	}

	void UnregisterUIToggleKeybind()
	{
		if (!g_keybindRegistered)
			return;

		if (g_self != nullptr &&
			g_self->hooks != nullptr &&
			g_self->hooks->Input != nullptr)
		{
			const char* toggleKey =
				PersistentIdFixConfig::GetUIToggleKey();

			if (toggleKey != nullptr &&
				toggleKey[0] != '\0')
			{
				g_self->hooks->Input->UnregisterKeybindByName(
					toggleKey,
					EModKeyEvent::Pressed,
					&OnUIToggleKeyPressed);
			}
		}

		g_keybindRegistered = false;
	}
}

namespace PersistentIdFixUI
{
	void CertificationFailureWarning::Initialize()
	{
		if (g_self == nullptr ||
			g_self->hooks == nullptr ||
			g_self->hooks->UI == nullptr)
		{
			return;
		}

		g_warningHints = {};
		g_warningHints.extra_window_flags =
			PluginWindowFlags_NoTitleBar |
			PluginWindowFlags_NoResize |
			PluginWindowFlags_NoScrollbar |
			PluginWindowFlags_NoBackground |
			PluginWindowFlags_NoSavedSettings |
			PluginWindowFlags_NoMouseInputs;

		static PluginWidgetDesc warningWidgetDesc = {
			"PersistentIdFix Certification Warning",
			&CertificationFailureWarning::Render,
			&g_warningHints
		};

		g_warningWidget =
			g_self->hooks->UI->RegisterWidget(
				&warningWidgetDesc);

		if (g_warningWidget == nullptr)
		{
			return;
		}

		g_self->hooks->UI->SetWidgetVisible(
			g_warningWidget,
			true);
	}

	void CertificationFailureWarning::Shutdown()
	{
		if (g_self != nullptr &&
			g_self->hooks != nullptr &&
			g_self->hooks->UI != nullptr &&
			g_warningWidget != nullptr)
		{
			g_self->hooks->UI->UnregisterWidget(
				g_warningWidget);
		}

		g_warningWidget = nullptr;

		ReleaseInputCapture();
		g_warningPopupOpen = false;
		g_openWarningGeneration = 0;
		g_warningHints = {};

		std::lock_guard<std::mutex> lock(g_warningMutex);
		g_warningGeneration = 0;
		g_reportedWarningGeneration = 0;
		g_pendingWarningGeneration = 0;
	}

	void CertificationFailureWarning::Update(
		std::uint64_t generation,
		bool certificationFailed)
	{
		std::lock_guard<std::mutex> lock(g_warningMutex);

		if (generation != g_warningGeneration)
		{
			g_warningGeneration = generation;
			g_pendingWarningGeneration = 0;

			if (generation != 0 &&
				g_reportedWarningGeneration != generation)
			{
				g_reportedWarningGeneration = 0;
			}
		}

		if (generation != 0 &&
			certificationFailed &&
			g_reportedWarningGeneration != generation)
		{
			g_reportedWarningGeneration = generation;
			g_pendingWarningGeneration = generation;
		}
	}

	void CertificationFailureWarning::Render(
		IModLoaderImGui* ui)
	{
		if (ui == nullptr)
		{
			return;
		}

		std::uint64_t generation = 0;
		std::uint64_t pendingGeneration = 0;

		{
			std::lock_guard<std::mutex> lock(g_warningMutex);
			generation = g_warningGeneration;
			pendingGeneration = g_pendingWarningGeneration;
		}

		const bool closedStalePopup =
			CloseForEndedGeneration(
				ui,
				generation);

		OpenPending(
			ui,
			generation,
			pendingGeneration,
			closedStalePopup);

		if (!g_warningPopupOpen)
		{
			return;
		}

		RenderPopup(
			ui,
			g_openWarningGeneration);
	}

	bool CertificationFailureWarning::CloseForEndedGeneration(
		IModLoaderImGui* ui,
		std::uint64_t generation)
	{
		if (!g_warningPopupOpen || generation == g_openWarningGeneration)
		{
			return false;
		}

		if (ui->BeginPopupModal(
			"Persistent-ID recycling unavailable###PersistentIdFixWarning",
			nullptr,
			0))
		{
			ui->CloseCurrentPopup();
			ui->EndPopup();
		}

		ReleaseInputCapture();
		g_warningPopupOpen = false;
		g_openWarningGeneration = 0;

		return true;
	}

	void CertificationFailureWarning::OpenPending(
		IModLoaderImGui* ui,
		std::uint64_t generation,
		std::uint64_t pendingGeneration,
		bool closedStalePopup)
	{
		if (closedStalePopup ||
			g_warningPopupOpen ||
			generation == 0 ||
			pendingGeneration != generation)
		{
			return;
		}

		ui->OpenPopup(
			"Persistent-ID recycling unavailable###PersistentIdFixWarning",
			0);
		g_warningPopupOpen = true;
		g_openWarningGeneration = generation;

		if (g_self != nullptr &&
			g_self->hooks != nullptr &&
			g_self->hooks->UI != nullptr &&
			g_self->hooks->UI->AcquireInputCapture != nullptr)
		{
			g_warningInputCapture =
				g_self->hooks->UI->AcquireInputCapture();
		}
	}

	void CertificationFailureWarning::RenderPopup(
		IModLoaderImGui* ui,
		std::uint64_t generation)
	{
		float displayWidth = 0.0f;
		ui->GetDisplaySize(&displayWidth, nullptr);

		float popupWidth = 440.0f;
		if (displayWidth > 0.0f && displayWidth < popupWidth + 32.0f)
		{
			popupWidth = displayWidth > 32.0f ? displayWidth - 32.0f : displayWidth;
		}

		ui->SetNextWindowSize(
			popupWidth,
			0.0f,
			PluginCond_Appearing);

		if (!ui->BeginPopupModal(
			"Persistent-ID recycling unavailable###PersistentIdFixWarning",
			nullptr,
			PluginWindowFlags_NoSavedSettings))
		{
			if (!ui->IsPopupOpen(
				"Persistent-ID recycling unavailable###PersistentIdFixWarning",
				0))
			{
				Dismiss(generation);
				ReleaseInputCapture();
				g_warningPopupOpen = false;
				g_openWarningGeneration = 0;
			}

			return;
		}

		ui->TextWrapped(
			"Persistent-ID recycling is unavailable for this world because source certification failed. This does not mean your save is corrupted.");

		constexpr char kDismissButtonLabel[] = "OK / Dismiss";
		constexpr float buttonWidth = 120.0f;
		const float contentStartX = ui->GetCursorPosX();
		float availableContentWidth = 0.0f;
		ui->GetContentRegionAvail(
			&availableContentWidth,
			nullptr);
		ui->SetCursorPosX(
			contentStartX + (availableContentWidth - buttonWidth) * 0.5f);

		if (ui->ButtonSized(
			kDismissButtonLabel,
			buttonWidth,
			ui->GetFrameHeight()))
		{
			ui->CloseCurrentPopup();
			Dismiss(generation);
			ReleaseInputCapture();
			g_warningPopupOpen = false;
			g_openWarningGeneration = 0;
		}

		ui->EndPopup();
	}

	void CertificationFailureWarning::ReleaseInputCapture()
	{
		if (g_warningInputCapture == nullptr)
		{
			return;
		}

		if (g_self != nullptr &&
			g_self->hooks != nullptr &&
			g_self->hooks->UI != nullptr &&
			g_self->hooks->UI->ReleaseInputCapture != nullptr)
		{
			g_self->hooks->UI->ReleaseInputCapture(
				g_warningInputCapture);
		}

		g_warningInputCapture = nullptr;
	}

	void CertificationFailureWarning::Dismiss(
		std::uint64_t generation)
	{
		std::lock_guard<std::mutex> lock(g_warningMutex);

		if (g_warningGeneration == generation &&
			g_pendingWarningGeneration == generation)
		{
			g_pendingWarningGeneration = 0;
		}
	}

	bool Initialize(IPluginSelf* self)
	{
		if (self == nullptr ||
			self->hooks == nullptr ||
			self->hooks->UI == nullptr)
		{
			return false;
		}

		if (g_widget != nullptr)
			return true;

		g_visible = false;

		UpdateHints();

		static PluginWidgetDesc widgetDesc = {
			"PersistentIdFix Live Statistics",
			&Render,
			&g_hints
		};

		g_widget =
			self->hooks->UI->RegisterWidget(
				&widgetDesc);

		if (g_widget == nullptr)
		{
			LOG_ERROR(
				"PersistentIdFix: failed to register statistics widget");

			return false;
		}

		self->hooks->UI->SetWidgetVisible(
			g_widget,
			false);

		if (!RegisterUIToggleKeybind())
		{
			self->hooks->UI->UnregisterWidget(
				g_widget);

			g_widget = nullptr;

			return false;
		}

		CertificationFailureWarning::Initialize();

		LOG_INFO(
			"PersistentIdFix: statistics widget initialized");

		return true;
	}

	void Shutdown()
	{
		CertificationFailureWarning::Shutdown();

		UnregisterUIToggleKeybind();

		if (g_self != nullptr &&
			g_self->hooks != nullptr &&
			g_self->hooks->UI != nullptr &&
			g_widget != nullptr)
		{
			g_self->hooks->UI->SetWidgetVisible(
				g_widget,
				false);

			g_self->hooks->UI->UnregisterWidget(
				g_widget);
		}

		g_widget = nullptr;
		g_visible = false;
		g_hints = {};
	}

	void Show()
	{
		if (g_self == nullptr ||
			g_self->hooks == nullptr ||
			g_self->hooks->NetMode == nullptr ||
			g_self->hooks->NetMode->GetNetMode == nullptr)
		{
			LOG_WARN(
				"PersistentIdFix: Show() ignored: "
				"network mode interface is unavailable");

			return;
		}

		const EPluginNetMode netMode =
			g_self->hooks->NetMode->GetNetMode();

		/*
		 * Local sessions own the PersistentIdFix statistics subsystem and
		 * therefore require an active local game session.
		 *
		 * Remote clients do not have a local PersistentIdFix game session.
		 * Their UI is backed entirely by the remote network session instead.
		 */
		const bool localSessionActive =
			PersistentIdFixSystem::IsSessionActive();

		const bool remoteSessionActive =
			netMode == EPluginNetMode::Client &&
			PersistentIdFixNetwork::IsSessionActive();

		if (!localSessionActive &&
			!remoteSessionActive)
		{
			LOG_INFO(
				"PersistentIdFix: Show() ignored: "
				"no active game session");

			g_visible = false;

			PersistentIdFixNetwork::SetUIVisible(false);

			return;
		}

		g_visible = true;

		/*
		 * Notify the network layer. For a remote client this sends the
		 * statistics subscription to the remote authority. For local
		 * sessions the network layer ignores the notification.
		 */
		PersistentIdFixNetwork::SetUIVisible(true);

		if (g_self->hooks->UI == nullptr ||
			g_widget == nullptr)
		{
			LOG_ERROR(
				"PersistentIdFix: Show() cannot display widget: "
				"UI interface or widget is unavailable");

			return;
		}

		g_self->hooks->UI->SetWidgetVisible(
			g_widget,
			true);

	}



	void Hide()
	{
		g_visible = false;

		/*
		 * This sends the client-side unsubscribe packet when this is a
		 * remote multiplayer session.
		 */
		PersistentIdFixNetwork::SetUIVisible(false);

		if (g_self != nullptr &&
			g_self->hooks != nullptr &&
			g_self->hooks->UI != nullptr &&
			g_widget != nullptr)
		{
			g_self->hooks->UI->SetWidgetVisible(
				g_widget,
				false);

		}
		else
		{
			LOG_ERROR(
				"PersistentIdFix: Hide() cannot hide widget: "
				"UI interface or widget is unavailable");
		}
	}

	bool IsVisible()
	{
		return g_visible;
	}
}

#endif // MODLOADER_CLIENT_BUILD

