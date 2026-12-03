#pragma once

#include <glm/glm.hpp>

struct GLFWwindow;
struct Transform;
class Camera;
class Scene;
class GuiLayer;
class Picker;
class ViewportManager;

// Gestisce l'interazione utente; non possiede Scene, Camera o GuiLayer.
// Il main gestisce il ciclo OpenGL e la costruzione della scena.
class InputController {
public:
    void update(GLFWwindow* window, Camera& camera, Scene& scene,
                GuiLayer& gui, const Picker& picker,
                ViewportManager& viewportManager, float dt);

    // Dopo update() e prima del disegno delle viewport:
    // applica la selezione pendente e restituisce l'Object sotto il mouse.
    int updateSelectionAndHover(GLFWwindow* window, Scene& scene,
                                Camera& camera, GuiLayer& gui,
                                const Picker& picker,
                                ViewportManager& viewportManager);

    // Overlay del nome dell'Object sotto il puntatore.
    static void drawHoveredLabel(const Scene& scene, int hoveredIndex);

    bool moveMode() const { return state_.moveMode; }
    bool moving() const { return state_.moving; }
    bool freeLook() const { return state_.freeLook; }

private:
    struct InputState {
        bool mouseDown = false;
        bool pickPending = false;
        double pickX=0,pickY=0;
        double pressedX=0,pressedY=0;
        bool canPick=false;
        bool draggingScene = false;
        int navigationRegionKind = -1;
        bool previousTab = false;
        bool previousSpace = false;
        bool previousDelete = false;
        bool previousF5 = false;
        bool previousF6 = false;
        bool freeLook = false;
        bool freeLookMouseReady = false;
        double freeLookLastX = 0.0;
        double freeLookLastY = 0.0;
        bool previousG = false;
        bool previousEscape = false;
        bool moveMode = false;
        bool moving = false;
        Transform* moveTarget = nullptr;
        glm::vec3 originalPosition{0.0f};
        glm::vec3 anchorAtPress{0.0f};
        glm::vec3 grabPoint{0.0f};
        glm::vec3 planeNormal{0.0f,1.0f,0.0f};
        glm::mat3 parentToWorld{1.0f};
        int dragRegionKind = 3;
        double lastX = 0.0;
        double lastY = 0.0;
    };

    InputState state_;
};
