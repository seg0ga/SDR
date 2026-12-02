#include "gui.h"
#include <SDL.h>
#include <SDL_opengl.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
#include "imgui.h"
#include "implot.h"
#include "backends/imgui_impl_sdl2.h"
#include "backends/imgui_impl_opengl3.h"

static void compute_fft_db(const std::vector<std::complex<double>> &samples, int fft_size, std::vector<float> &out_db) {
    out_db.assign(fft_size, -120.0f);
    if (samples.empty() || fft_size <= 0 || (fft_size & (fft_size - 1)) != 0) {
        return;
    }

    static std::vector<std::complex<double>> buf;
    buf.assign(fft_size, std::complex<double>(0.0, 0.0));

    const int copy_count = std::min(static_cast<int>(samples.size()), fft_size);
    const double two_pi = 6.28318530717958647692;
    for (int i = 0; i < copy_count; ++i) {
        const double win = 0.5 * (1.0 - std::cos(two_pi * i / (fft_size - 1)));
        buf[i] = samples[i] * win;
    }

    for (int i = 1, j = 0; i < fft_size; ++i) {
        int bit = fft_size >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(buf[i], buf[j]);
        }
    }

    for (int len = 2; len <= fft_size; len <<= 1) {
        const double ang = -two_pi / len;
        const std::complex<double> wlen(std::cos(ang), std::sin(ang));
        for (int i = 0; i < fft_size; i += len) {
            std::complex<double> w(1.0, 0.0);
            for (int j = 0; j < len / 2; ++j) {
                const std::complex<double> u = buf[i + j];
                const std::complex<double> v = buf[i + j + len / 2] * w;
                buf[i + j] = u + v;
                buf[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }

    const int half = fft_size / 2;
    const double norm = static_cast<double>(fft_size) * 2500.0;
    for (int k = 0; k < fft_size; ++k) {
        const int shifted = (k + half) % fft_size;
        const double mag = std::abs(buf[shifted]) / norm;
        out_db[k] = static_cast<float>(20.0 * std::log10(mag + 1e-6));
    }
}

static void apply_theme(bool dark) {
    ImGuiStyle &style = ImGui::GetStyle();
    style.WindowRounding    = 6.0f;
    style.FrameRounding     = 4.0f;
    style.PopupRounding     = 4.0f;
    style.ScrollbarRounding = 4.0f;
    style.GrabRounding      = 4.0f;
    style.TabRounding       = 4.0f;

    style.WindowPadding     = ImVec2(10.0f, 10.0f);
    style.FramePadding      = ImVec2(8.0f, 6.0f);
    style.ItemSpacing       = ImVec2(8.0f, 7.0f);
    style.ItemInnerSpacing  = ImVec2(6.0f, 4.0f);
    style.WindowBorderSize  = 0.0f;
    style.ChildBorderSize   = 1.0f;
    style.FrameBorderSize   = 1.0f;

    ImVec4 *c = style.Colors;
    ImPlotStyle &plot_style = ImPlot::GetStyle();
    plot_style.PlotBorderSize = 1.0f;

    if (dark) {
        c[ImGuiCol_WindowBg]             = ImVec4(0.09f, 0.10f, 0.12f, 1.00f);
        c[ImGuiCol_ChildBg]              = ImVec4(0.12f, 0.13f, 0.16f, 1.00f);
        c[ImGuiCol_PopupBg]              = ImVec4(0.14f, 0.16f, 0.20f, 0.98f);
        c[ImGuiCol_Border]               = ImVec4(0.20f, 0.23f, 0.28f, 1.00f);
        c[ImGuiCol_FrameBg]              = ImVec4(0.08f, 0.09f, 0.11f, 1.00f);
        c[ImGuiCol_FrameBgHovered]       = ImVec4(0.16f, 0.18f, 0.23f, 1.00f);
        c[ImGuiCol_FrameBgActive]        = ImVec4(0.20f, 0.24f, 0.30f, 1.00f);
        c[ImGuiCol_TitleBg]              = ImVec4(0.09f, 0.10f, 0.12f, 1.00f);
        c[ImGuiCol_TitleBgActive]        = ImVec4(0.12f, 0.14f, 0.18f, 1.00f);
        c[ImGuiCol_ScrollbarBg]          = ImVec4(0.08f, 0.09f, 0.11f, 1.00f);
        c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.22f, 0.26f, 0.32f, 1.00f);
        c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.28f, 0.33f, 0.40f, 1.00f);
        c[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.35f, 0.42f, 0.50f, 1.00f);
        c[ImGuiCol_CheckMark]            = ImVec4(0.24f, 0.70f, 0.98f, 1.00f);
        c[ImGuiCol_SliderGrab]           = ImVec4(0.24f, 0.70f, 0.98f, 1.00f);
        c[ImGuiCol_SliderGrabActive]     = ImVec4(0.38f, 0.80f, 1.00f, 1.00f);
        c[ImGuiCol_Button]               = ImVec4(0.16f, 0.18f, 0.23f, 1.00f);
        c[ImGuiCol_ButtonHovered]        = ImVec4(0.22f, 0.27f, 0.35f, 1.00f);
        c[ImGuiCol_ButtonActive]         = ImVec4(0.28f, 0.35f, 0.45f, 1.00f);
        c[ImGuiCol_Header]               = ImVec4(0.18f, 0.22f, 0.28f, 1.00f);
        c[ImGuiCol_HeaderHovered]        = ImVec4(0.24f, 0.30f, 0.38f, 1.00f);
        c[ImGuiCol_HeaderActive]         = ImVec4(0.28f, 0.36f, 0.46f, 1.00f);
        c[ImGuiCol_Separator]            = ImVec4(0.20f, 0.23f, 0.28f, 1.00f);
        c[ImGuiCol_Text]                 = ImVec4(0.92f, 0.94f, 0.96f, 1.00f);
        c[ImGuiCol_TextDisabled]         = ImVec4(0.52f, 0.56f, 0.62f, 1.00f);

        plot_style.Colors[ImPlotCol_PlotBg]       = ImVec4(0.07f, 0.08f, 0.10f, 1.00f);
        plot_style.Colors[ImPlotCol_PlotBorder]   = ImVec4(0.20f, 0.23f, 0.28f, 1.00f);
        plot_style.Colors[ImPlotCol_LegendBg]     = ImVec4(0.10f, 0.11f, 0.14f, 0.88f);
        plot_style.Colors[ImPlotCol_LegendBorder] = ImVec4(0.20f, 0.23f, 0.28f, 0.80f);
        plot_style.Colors[ImPlotCol_AxisGrid]     = ImVec4(0.16f, 0.18f, 0.23f, 0.65f);
        plot_style.Colors[ImPlotCol_AxisText]     = ImVec4(0.72f, 0.76f, 0.82f, 1.00f);
        plot_style.Colors[ImPlotCol_TitleText]    = ImVec4(0.92f, 0.94f, 0.96f, 1.00f);
    } else {
        c[ImGuiCol_WindowBg]             = ImVec4(0.94f, 0.95f, 0.97f, 1.00f);
        c[ImGuiCol_ChildBg]              = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
        c[ImGuiCol_PopupBg]              = ImVec4(1.00f, 1.00f, 1.00f, 0.98f);
        c[ImGuiCol_Border]               = ImVec4(0.82f, 0.85f, 0.90f, 1.00f);
        c[ImGuiCol_FrameBg]              = ImVec4(0.96f, 0.97f, 0.98f, 1.00f);
        c[ImGuiCol_FrameBgHovered]       = ImVec4(0.90f, 0.92f, 0.96f, 1.00f);
        c[ImGuiCol_FrameBgActive]        = ImVec4(0.84f, 0.88f, 0.94f, 1.00f);
        c[ImGuiCol_TitleBg]              = ImVec4(0.92f, 0.94f, 0.97f, 1.00f);
        c[ImGuiCol_TitleBgActive]        = ImVec4(0.88f, 0.91f, 0.95f, 1.00f);
        c[ImGuiCol_ScrollbarBg]          = ImVec4(0.94f, 0.95f, 0.97f, 1.00f);
        c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.75f, 0.78f, 0.84f, 1.00f);
        c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.65f, 0.70f, 0.78f, 1.00f);
        c[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.55f, 0.60f, 0.70f, 1.00f);
        c[ImGuiCol_CheckMark]            = ImVec4(0.12f, 0.48f, 0.90f, 1.00f);
        c[ImGuiCol_SliderGrab]           = ImVec4(0.12f, 0.48f, 0.90f, 1.00f);
        c[ImGuiCol_SliderGrabActive]     = ImVec4(0.08f, 0.40f, 0.80f, 1.00f);
        c[ImGuiCol_Button]               = ImVec4(0.92f, 0.94f, 0.97f, 1.00f);
        c[ImGuiCol_ButtonHovered]        = ImVec4(0.85f, 0.89f, 0.95f, 1.00f);
        c[ImGuiCol_ButtonActive]         = ImVec4(0.78f, 0.84f, 0.92f, 1.00f);
        c[ImGuiCol_Header]               = ImVec4(0.88f, 0.92f, 0.97f, 1.00f);
        c[ImGuiCol_HeaderHovered]        = ImVec4(0.82f, 0.88f, 0.95f, 1.00f);
        c[ImGuiCol_HeaderActive]         = ImVec4(0.76f, 0.82f, 0.90f, 1.00f);
        c[ImGuiCol_Separator]            = ImVec4(0.84f, 0.87f, 0.92f, 1.00f);
        c[ImGuiCol_Text]                 = ImVec4(0.12f, 0.14f, 0.18f, 1.00f);
        c[ImGuiCol_TextDisabled]         = ImVec4(0.48f, 0.52f, 0.58f, 1.00f);

        plot_style.Colors[ImPlotCol_PlotBg]       = ImVec4(0.98f, 0.99f, 1.00f, 1.00f);
        plot_style.Colors[ImPlotCol_PlotBorder]   = ImVec4(0.82f, 0.85f, 0.90f, 1.00f);
        plot_style.Colors[ImPlotCol_LegendBg]     = ImVec4(1.00f, 1.00f, 1.00f, 0.92f);
        plot_style.Colors[ImPlotCol_LegendBorder] = ImVec4(0.82f, 0.85f, 0.90f, 0.80f);
        plot_style.Colors[ImPlotCol_AxisGrid]     = ImVec4(0.86f, 0.89f, 0.93f, 0.80f);
        plot_style.Colors[ImPlotCol_AxisText]     = ImVec4(0.24f, 0.28f, 0.34f, 1.00f);
        plot_style.Colors[ImPlotCol_TitleText]    = ImVec4(0.12f, 0.14f, 0.18f, 1.00f);
    }
}

void run_gui(SignalData &data) {
    SDL_Init(SDL_INIT_VIDEO);

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    SDL_Window *window = SDL_CreateWindow(
        "SDR Transceiver",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 680,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_GLContext context = SDL_GL_CreateContext(window);
    SDL_GL_SetSwapInterval(1);

    ImGui::CreateContext();
    ImPlot::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;

    static bool dark_mode = true;
    apply_theme(dark_mode);

    ImGui_ImplSDL2_InitForOpenGL(window, context);
    ImGui_ImplOpenGL3_Init("#version 330");

    static double freq1 = 800.0;
    static double freq2 = 850.0;
    static double sample_rate = 1.0;
    static int amplitude = 1500;
    static int rx_gain = 50;
    static int tx_gain = 50;
    static int mod_mode = 0; // 0 - BPSK, 1 - QPSK

    const ImPlotFlags plot_flags = ImPlotFlags_NoMenus;

    constexpr int wf_fft_size = 512;
    constexpr int wf_rows = 128;
    std::vector<float> wf_data(wf_rows * wf_fft_size, -100.0f);
    std::vector<float> wf_row(wf_fft_size, -100.0f);
    static float wf_min_db = -90.0f;
    static float wf_max_db = 0.0f;
    static bool wf_paused = false;

    while (data.running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT ||
                (event.type == SDL_WINDOWEVENT &&
                 event.window.event == SDL_WINDOWEVENT_CLOSE &&
                 event.window.windowID == SDL_GetWindowID(window))) {
                data.running = false;
            }
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        const ImGuiViewport *viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->Pos);
        ImGui::SetNextWindowSize(viewport->Size);
        ImGui::Begin("MainLayout", nullptr,
            ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoSavedSettings);

        ImGui::BeginChild("TopHeader", ImVec2(0, 34.0f), false);
        {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("PLUTO SDR");

            const float btn_w = 110.0f;
            ImGui::SameLine(ImGui::GetWindowWidth() - btn_w - ImGui::GetStyle().WindowPadding.x);
            if (ImGui::Button(dark_mode ? "Dark" : "Light", ImVec2(btn_w, 24.0f))) {
                dark_mode = !dark_mode;
                apply_theme(dark_mode);
            }
        }
        ImGui::EndChild();
        ImGui::Separator();
        ImGui::Spacing();

        const ImVec2 available = ImGui::GetContentRegionAvail();

        const float settings_w = std::clamp(available.x * 0.25f, 220.0f, 320.0f);
        const float plots_total_w = available.x - settings_w - ImGui::GetStyle().ItemSpacing.x;

        ImGui::BeginChild("SettingsPanel", ImVec2(settings_w, available.y), true);
        {
            ImGui::TextUnformatted("Settings");
            ImGui::Separator();
            ImGui::Spacing();

            ImGui::TextDisabled("Frequency 1");
            ImGui::SetNextItemWidth(-50.0f);
            ImGui::InputDouble("##freq1", &freq1, 1.0, 10.0, "%.3f");
            ImGui::SameLine();
            ImGui::TextUnformatted("MHz");

            ImGui::Spacing();
            ImGui::TextDisabled("Frequency 2");
            ImGui::SetNextItemWidth(-50.0f);
            ImGui::InputDouble("##freq2", &freq2, 1.0, 10.0, "%.3f");
            ImGui::SameLine();
            ImGui::TextUnformatted("MHz");

            ImGui::Spacing();
            ImGui::TextDisabled("Sample Rate");
            ImGui::SetNextItemWidth(-50.0f);
            ImGui::InputDouble("##sample_rate", &sample_rate, 0.5, 1.0, "%.3f");
            ImGui::SameLine();
            ImGui::TextUnformatted("MHz");

            ImGui::Spacing();
            ImGui::TextDisabled("Amplitude");
            ImGui::SetNextItemWidth(-1);
            ImGui::SliderInt("##amplitude", &amplitude, 0, 4000, "%d");

            ImGui::Spacing();
            ImGui::TextDisabled("RX Gain");
            ImGui::SetNextItemWidth(-1);
            ImGui::SliderInt("##rx_gain", &rx_gain, 0, 75, "%d dB");

            ImGui::Spacing();
            ImGui::TextDisabled("TX Gain");
            ImGui::SetNextItemWidth(-1);
            ImGui::SliderInt("##tx_gain", &tx_gain, 0, 75, "%d dB");

            ImGui::Spacing();
            ImGui::TextDisabled("Transmission Mode");

            const float seg_w = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2.0f;
            const bool is_bpsk = (mod_mode == 0);
            if (is_bpsk) {
                ImGui::PushStyleColor(ImGuiCol_Button, dark_mode ? ImVec4(0.20f, 0.55f, 0.88f, 1.0f) : ImVec4(0.12f, 0.48f, 0.90f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
            }
            if (ImGui::Button("BPSK", ImVec2(seg_w, 24.0f))) mod_mode = 0;
            if (is_bpsk) ImGui::PopStyleColor(2);

            ImGui::SameLine();
            const bool is_qpsk = (mod_mode == 1);
            if (is_qpsk) {
                ImGui::PushStyleColor(ImGuiCol_Button, dark_mode ? ImVec4(0.20f, 0.55f, 0.88f, 1.0f) : ImVec4(0.12f, 0.48f, 0.90f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
            }
            if (ImGui::Button("QPSK", ImVec2(seg_w, 24.0f))) mod_mode = 1;
            if (is_qpsk) ImGui::PopStyleColor(2);
        }
        ImGui::EndChild();

        ImGui::SameLine();

        const int count = static_cast<int>(data.samples.size());

        if (!wf_paused && count > 0) {
            compute_fft_db(data.samples, wf_fft_size, wf_row);
            std::memmove(wf_data.data() + wf_fft_size, wf_data.data(),
                         sizeof(float) * static_cast<size_t>((wf_rows - 1) * wf_fft_size));
            std::memcpy(wf_data.data(), wf_row.data(), sizeof(float) * static_cast<size_t>(wf_fft_size));
        }

        const ImVec4 col_i    = dark_mode ? ImVec4(0.20f, 0.75f, 1.00f, 0.90f) : ImVec4(0.05f, 0.50f, 0.85f, 0.95f);
        const ImVec4 col_q    = dark_mode ? ImVec4(1.00f, 0.60f, 0.20f, 0.90f) : ImVec4(0.88f, 0.45f, 0.05f, 0.95f);
        const ImVec4 col_mag  = dark_mode ? ImVec4(0.20f, 0.85f, 0.55f, 0.95f) : ImVec4(0.08f, 0.65f, 0.40f, 0.95f);
        const ImVec4 col_dots = dark_mode ? ImVec4(0.20f, 0.75f, 1.00f, 0.85f) : ImVec4(0.05f, 0.50f, 0.85f, 0.85f);

        ImGui::BeginChild("PlotsPanel", ImVec2(plots_total_w, available.y), false);
        if (ImGui::BeginTabBar("PlotTabs")) {
            if (ImGui::BeginTabItem("Signals")) {
                const ImVec2 tab_avail = ImGui::GetContentRegionAvail();
                const float plot_w = (tab_avail.x - ImGui::GetStyle().ItemSpacing.x) / 2.0f;

                if (ImPlot::BeginPlot("Constellation (I and Q)", ImVec2(plot_w, tab_avail.y),
                                     plot_flags | ImPlotFlags_NoLegend | ImPlotFlags_Equal)) {
                    ImPlot::SetupAxes("I", "Q");
                    ImPlot::SetupAxesLimits(-2500, 2500, -2500, 2500);

                    ImPlotSpec spec_dots;
                    spec_dots.Marker = ImPlotMarker_Circle;
                    spec_dots.MarkerSize = 2.5f;
                    spec_dots.MarkerFillColor = col_dots;
                    spec_dots.MarkerLineColor = col_dots;
                    spec_dots.LineWeight = 1.0f;
                    const int const_count = count / 10;
                    ImPlot::PlotScatterG("IQ", [](int index, void *ptr) {
                        auto &signal = *static_cast<SignalData *>(ptr);
                        return ImPlotPoint(signal.samples[index * 10].real(), signal.samples[index * 10].imag());
                    }, &data, const_count, spec_dots);
                    ImPlot::EndPlot();
                }

                ImGui::SameLine();

                ImPlot::SetNextAxesToFit();
                if (ImPlot::BeginPlot("Amplitude vs Time", ImVec2(plot_w, tab_avail.y), plot_flags)) {
                    ImPlot::SetupAxes("Time, ms", "Amplitude");

                    ImPlotSpec spec_i;
                    spec_i.LineColor = col_i;
                    spec_i.LineWeight = 1.5f;
                    ImPlot::PlotLineG("I", [](int index, void *ptr) {
                        auto &signal = *static_cast<SignalData *>(ptr);
                        return ImPlotPoint(1000.0 * index / signal.sample_rate, signal.samples[index].real());
                    }, &data, count, spec_i);

                    ImPlotSpec spec_q;
                    spec_q.LineColor = col_q;
                    spec_q.LineWeight = 1.5f;
                    ImPlot::PlotLineG("Q", [](int index, void *ptr) {
                        auto &signal = *static_cast<SignalData *>(ptr);
                        return ImPlotPoint(1000.0 * index / signal.sample_rate, signal.samples[index].imag());
                    }, &data, count, spec_q);

                    ImPlotSpec spec_mag;
                    spec_mag.LineColor = col_mag;
                    spec_mag.LineWeight = 1.8f;
                    ImPlot::PlotLineG("|IQ|", [](int index, void *ptr) {
                        auto &signal = *static_cast<SignalData *>(ptr);
                        return ImPlotPoint(1000.0 * index / signal.sample_rate, std::abs(signal.samples[index]));
                    }, &data, count, spec_mag);
                    ImPlot::EndPlot();
                }

                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Waterfall")) {
                if (ImGui::Button(wf_paused ? "Resume" : "Pause", ImVec2(80.0f, 0.0f))) {
                    wf_paused = !wf_paused;
                }
                ImGui::SameLine();
                if (ImGui::Button("Clear", ImVec2(80.0f, 0.0f))) {
                    std::fill(wf_data.begin(), wf_data.end(), -120.0f);
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(160.0f);
                ImGui::DragFloatRange2("##wf_range", &wf_min_db, &wf_max_db, 1.0f, -140.0f, 20.0f, "Min: %.0f dB", "Max: %.0f dB");

                const ImVec2 wf_avail = ImGui::GetContentRegionAvail();
                const float scale_w = 72.0f;
                const float wf_plot_w = std::max(100.0f, wf_avail.x - scale_w - ImGui::GetStyle().ItemSpacing.x);
                const double center_mhz = (data.center_freq > 0.0 ? data.center_freq : freq1 * 1e6) / 1e6;
                const double half_bw_mhz = (data.sample_rate > 0.0 ? data.sample_rate : 1e6) / 2e6;

                ImPlot::PushColormap(ImPlotColormap_Viridis);
                ImPlot::SetNextAxesToFit();
                if (ImPlot::BeginPlot("Waterfall Spectrogram", ImVec2(wf_plot_w, wf_avail.y),
                                     plot_flags | ImPlotFlags_NoLegend)) {
                    ImPlot::SetupAxes("Frequency, MHz", "History (frames)");
                    ImPlot::SetupAxisFormat(ImAxis_X1, "%.2f");
                    ImPlot::PlotHeatmap("##waterfall", wf_data.data(), wf_rows, wf_fft_size,
                                        wf_min_db, wf_max_db, nullptr,
                                        ImPlotPoint(center_mhz - half_bw_mhz, -static_cast<double>(wf_rows)),
                                        ImPlotPoint(center_mhz + half_bw_mhz, 0.0));
                    ImPlot::EndPlot();
                }
                ImGui::SameLine();
                ImPlot::ColormapScale("##wf_scale", wf_min_db, wf_max_db, ImVec2(scale_w, wf_avail.y), "%.0f dB");
                ImPlot::PopColormap();

                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }
        ImGui::EndChild();

        ImGui::End();

        ImGui::Render();
        int width_pixels, height_pixels;
        SDL_GL_GetDrawableSize(window, &width_pixels, &height_pixels);
        glViewport(0, 0, width_pixels, height_pixels);

        if (dark_mode) {
            glClearColor(0.09f, 0.10f, 0.12f, 1.0f);
        } else {
            glClearColor(0.94f, 0.95f, 0.97f, 1.0f);
        }
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
}
