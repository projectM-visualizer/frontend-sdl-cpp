#include "ProjectMGUI.h"

#include "ProjectMWrapper.h"
#include "SDLRenderingWindow.h"

#include "AboutWindow.h"
#include "AnonymousProFont.h"
#include "FontAwesomeIconsRegular7.h"
#include "FontAwesomeIconsSolid7.h"
#include "HelpWindow.h"
#include "LiberationSansFont.h"
#include "MainMenu.h"
#include "PresetEditorGUI.h"
#include "SettingsWindow.h"
#include "ToastMessage.h"

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl2.h"

#include <Poco/NotificationCenter.h>

#include <Poco/Util/Application.h>

#include <memory>
#include <utility>

ProjectMGUI::ProjectMGUI()
    : _mainMenu(std::make_unique<MainMenu>(*this))
    , _settingsWindow(std::make_unique<SettingsWindow>(*this))
    , _aboutWindow(std::make_unique<AboutWindow>(*this))
    , _helpWindow(std::make_unique<HelpWindow>())
{
}

ProjectMGUI::~ProjectMGUI() = default;

const char* ProjectMGUI::name() const
{
    return "Preset Selection GUI";
}

void ProjectMGUI::initialize(Poco::Util::Application& app)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();

    Poco::Path userConfigurationDir = Poco::Path::configHome();
    userConfigurationDir.makeDirectory().append("projectM/");
    userConfigurationDir.setFileName(app.config().getString("application.baseName") + ".UI.ini");
    _uiIniFileName = userConfigurationDir.toString();

    io.IniFilename = _uiIniFileName.c_str();

    ImGui::StyleColorsDark();

    auto& renderingWindow = Poco::Util::Application::instance().getSubsystem<SDLRenderingWindow>();
    auto& projectMWrapper = Poco::Util::Application::instance().getSubsystem<ProjectMWrapper>();

    _projectMWrapper = &projectMWrapper;
    _renderingWindow = renderingWindow.GetRenderingWindow();
    _glContext = renderingWindow.GetGlContext();

    ImGui_ImplSDL2_InitForOpenGL(_renderingWindow, _glContext);
    ImGui_ImplOpenGL3_Init("#version 150");

    UpdateFontSize();

    // Set a sensible minimum window size to prevent layout assertions
    auto& style = ImGui::GetStyle();
    style.WindowMinSize = {128, 128};

    Poco::NotificationCenter::defaultCenter().addObserver(_displayToastNotificationObserver);
}

void ProjectMGUI::uninitialize()
{
    Poco::NotificationCenter::defaultCenter().removeObserver(_displayToastNotificationObserver);

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();

    _projectMWrapper = nullptr;
    _renderingWindow = nullptr;
    _glContext = nullptr;
}

void ProjectMGUI::UpdateFontSize()
{
    ImGuiIO& io = ImGui::GetIO();

    auto displayIndex = SDL_GetWindowDisplayIndex(_renderingWindow);
    if (displayIndex < 0)
    {
        poco_debug_f1(_logger, "Could not get display index for application window: %s", std::string(SDL_GetError()));
        return;
    }

    auto newScalingFactor = GetScalingFactor();

    // Only interested in changes of .05 or more
    if (std::abs(_textScalingFactor - newScalingFactor) < 0.05)
    {
        return;
    }

    poco_debug_f3(_logger, "Scaling factor change for display %?d: %hf -> %hf", displayIndex, _textScalingFactor, newScalingFactor);

    _textScalingFactor = newScalingFactor;

    io.Fonts->Clear();

    ImFontConfig configMainFont;
    configMainFont.MergeMode = false;

    ImFontConfig configIconFont;
    configIconFont.MergeMode = true;
    configIconFont.GlyphMinAdvanceX = floor(24.0f * _textScalingFactor);

    _uiFont = io.Fonts->AddFontFromMemoryCompressedTTF(&AnonymousPro_compressed_data, AnonymousPro_compressed_size, floor(24.0f * _textScalingFactor), &configMainFont);
    io.Fonts->AddFontFromMemoryCompressedTTF(&FontAwesomeIconsSolid7_compressed_data, FontAwesomeIconsSolid7_compressed_size, floor(24.0f * _textScalingFactor), &configIconFont);
    io.Fonts->AddFontFromMemoryCompressedTTF(&FontAwesomeIconsRegular7_compressed_data, FontAwesomeIconsRegular7_compressed_size, floor(24.0f * _textScalingFactor), &configIconFont);

    _toastFont = io.Fonts->AddFontFromMemoryCompressedTTF(&LiberationSans_compressed_data, LiberationSans_compressed_size, floor(40.0f * _textScalingFactor), &configMainFont);
    io.Fonts->Build();

    ImGui::GetStyle().ScaleAllSizes(1.0);
}

void ProjectMGUI::ProcessInput(const SDL_Event& event)
{
    ImGui_ImplSDL2_ProcessEvent(&event);
}

void ProjectMGUI::Toggle()
{
    _visible = !_visible;
}

void ProjectMGUI::Visible(bool visible)
{
    _visible = visible;
}

bool ProjectMGUI::Visible() const
{
    return _visible;
}

void ProjectMGUI::Draw()
{
    // Don't render UI at all if there's no need.
    if (!_toast && !_visible)
    {
        // Otherwise the next toast's first frame counts all the time since
        // the UI was last drawn and uses up its display time at once.
        _lastFrameTicks = 0;
        return;
    }

    if (_userScalingFactor != GetClampedUserScalingFactor())
    {
        UpdateFontSize();
    }

    ImGui_ImplSDL2_NewFrame();
    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();

    float secondsSinceLastFrame = .0f;
    if (_lastFrameTicks == 0)
    {
        _lastFrameTicks = SDL_GetTicks64();
    }
    else
    {
        auto currentFrameTicks = SDL_GetTicks64();
        secondsSinceLastFrame = static_cast<float>(currentFrameTicks - _lastFrameTicks) * .001f;
        _lastFrameTicks = currentFrameTicks;
    }

    if (_toast)
    {
        if (!_toast->Draw(secondsSinceLastFrame))
        {
            _toast.reset();
        }
    }

    if (_visible)
    {
        if (_presetEditorGUI)
        {
            _presetEditorGUI->Draw();
            if (_presetEditorGUI->Done())
            {
                _presetEditorGUI.reset();
            }
        }
        else
        {
            _mainMenu->Draw();
            _settingsWindow->Draw();
            _aboutWindow->Draw();
            _helpWindow->Draw();
        }
    }

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

bool ProjectMGUI::WantsKeyboardInput()
{
    auto& io = ImGui::GetIO();
    return io.WantCaptureKeyboard;
}

bool ProjectMGUI::WantsMouseInput()
{
    auto& io = ImGui::GetIO();
    return io.WantCaptureMouse;
}

void ProjectMGUI::PushToastFont()
{
    ImGui::PushFont(_toastFont);
}

void ProjectMGUI::PushUIFont()
{
    ImGui::PushFont(_uiFont);
}

void ProjectMGUI::PushSolidIconsFont()
{
    ImGui::PushFont(_fontAwesomeIconsSolid);
}

void ProjectMGUI::PushRegularIconsFont()
{
    ImGui::PushFont(_fontAwesomeIconsRegular);
}

void ProjectMGUI::PopFont()
{
    ImGui::PopFont();
}

void ProjectMGUI::ShowPresetEditor(const std::string& presetFileName)
{
    _presetEditorGUI = std::make_unique<Editor::PresetEditorGUI>(*this);
    _presetEditorGUI->Show(presetFileName);
}

void ProjectMGUI::ShowSettingsWindow()
{
    _settingsWindow->Show();
}

void ProjectMGUI::ShowAboutWindow()
{
    _aboutWindow->Show();
}

void ProjectMGUI::ShowHelpWindow()
{
    _helpWindow->Show();
}

float ProjectMGUI::GetScalingFactor()
{
    int windowWidth;
    int windowHeight;
    int renderWidth;
    int renderHeight;

    SDL_GetWindowSize(_renderingWindow, &windowWidth, &windowHeight);
    SDL_GL_GetDrawableSize(_renderingWindow, &renderWidth, &renderHeight);

    _userScalingFactor = GetClampedUserScalingFactor();

    // If the OS has a scaled UI, this will return the inverse factor. E.g. if the display is scaled to 200%,
    // the renderWidth (in actual pixels) will be twice as much as the "virtual" unscaled window width.
    return ((static_cast<float>(windowWidth) / static_cast<float>(renderWidth)) + (static_cast<float>(windowHeight) / static_cast<float>(renderHeight))) * 0.5f * _userScalingFactor;
}

float ProjectMGUI::GetClampedUserScalingFactor()
{
    return std::min(3.0f, std::max(0.1f, static_cast<float>(Poco::Util::Application::instance().config().getDouble("window.uiScale", 1.0))));
}

void ProjectMGUI::DisplayToastNotificationHandler(const Poco::AutoPtr<DisplayToastNotification>& notification)
{
    if (Poco::Util::Application::instance().config().getBool("projectM.displayToasts", true))
    {
        _toast = std::make_unique<ToastMessage>(notification->ToastText(), 3.0f);
    }
}
