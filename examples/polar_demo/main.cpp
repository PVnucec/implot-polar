// Demo for implot_polar: a polar line plot (cardioid, radians), a spiral and
// a random scatter with degree input, and a live polar mouse readout.
// Wheel over a plot zooms (origin stays centered); double-click fits the data.

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "implot.h"
#include "implot_polar/implot_polar.h"

#include <GLFW/glfw3.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>

int main(int, char**) {
    if (!glfwInit())
        return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(1360, 560, "implot_polar demo", nullptr, nullptr);
    if (!window)
        return 1;
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    // Cardioid r = 1 + cos(theta), theta in radians.
    const int N = 360;
    static float theta[N], cardioid[N];
    for (int i = 0; i < N; i++) {
        theta[i]    = (float)(2.0 * IMPLOT_POLAR_PI * i / N);
        cardioid[i] = (float)(1.0 + std::cos(theta[i]));
    }

    // Spiral r = theta, theta in radians.
    static float spiral_t[N], spiral_r[N];
    for (int i = 0; i < N; i++) {
        spiral_t[i] = (float)(4.0 * IMPLOT_POLAR_PI * i / N);
        spiral_r[i] = (float)(spiral_t[i] / (4.0 * IMPLOT_POLAR_PI) * 2.0);
    }

    // Random scatter, theta in degrees, r in [0, 2].
    const int M = 200;
    static float sc_t[M], sc_r[M];
    std::srand(42);
    for (int i = 0; i < M; i++) {
        sc_t[i] = (float)(std::rand() % 360);
        sc_r[i] = (float)(2.0 * std::rand() / RAND_MAX);
    }

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowSize(ImVec2(1300, 520), ImGuiCond_FirstUseEver);
        ImGui::Begin("implot_polar demo");

        if (ImPlotPolar::BeginPolarPlot("Cardioid r = 1 + cos(theta)", ImVec2(400, 400))) {
            ImPlotPolar::SetupPolarLimits(2.0);
            ImPlotPolarStyle st;
            st.AngularDivisions = 8; // 45-degree (pi/4) spokes
            ImPlotPolar::SetupPolarStyle(st);
            ImPlotPolar::PlotPolarLine("cardioid", theta, cardioid, N);
            ImPlotPolar::EndPolarPlot();
        }
        ImGui::SameLine();
        if (ImPlotPolar::BeginPolarPlot("Spiral (degrees input)", ImVec2(400, 400), ImPlotPolarFlags_Degrees)) {
            ImPlotPolar::SetupPolarLimits(2.0);
            // convert radian spiral to degrees for this plot
            static float sp_deg[N];
            for (int i = 0; i < N; i++)
                sp_deg[i] = (float)(spiral_t[i] * 180.0 / IMPLOT_POLAR_PI);
            ImPlotPolar::PlotPolarLine("spiral", sp_deg, spiral_r, N);
            ImPlotPolar::EndPolarPlot();
        }
        ImGui::SameLine();
        if (ImPlotPolar::BeginPolarPlot("Random scatter (degrees)", ImVec2(400, 400), ImPlotPolarFlags_Degrees)) {
            ImPlotPolar::SetupPolarLimits(2.0);
            ImPlotPolar::PlotPolarScatter("pts", sc_t, sc_r, M);
            ImPlotPolar::EndPolarPlot();
        }

        ImGui::Spacing();
        ImGui::BeginChild("readout", ImVec2(400, 60), true);
        ImGui::Text("hover a polar plot to read (theta, r):");
        if (ImPlotPolar::IsPolarHovered()) {
            const ImPlotPoint p = ImPlotPolar::GetPolarMousePos();
            ImGui::Text("theta = %.2f", p.x);
            ImGui::Text("r     = %.3f", p.y);
        } else {
            ImGui::TextDisabled("not hovered");
        }
        ImGui::EndChild();

        ImGui::End();

        ImGui::Render();
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
