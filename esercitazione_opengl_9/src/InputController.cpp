#include "InputController.h"

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <string>

#include "Camera.h"
#include "Scene.h"
#include "GuiLayer.h"
#include "Picker.h"
#include "ViewportManager.h"



// Restituisce la trasformazione selezionata e la matrice del suo sistema padre.
// La matrice serve a convertire gli spostamenti world in coordinate locali.
static bool selectedTransform(Scene& scene, const GuiLayer& gui,
                              Transform*& target, glm::mat3& parentLinear,
                              glm::vec3& anchor) {
    target=nullptr;
    parentLinear=glm::mat3(1.0f);
    if (gui.selected()<0 ||
        static_cast<std::size_t>(gui.selected())>=scene.objectCount()) return false;
    const std::size_t index=static_cast<std::size_t>(gui.selected());
    target=&scene.object(index);
    return scene.objectAnchorWorld(index,anchor);
}

// Intersezione con il piano scelto, escludendo raggi quasi paralleli.
static bool rayPlanePoint(const PickingRay& ray, const glm::vec3& point,
                          const glm::vec3& normal, glm::vec3& result) {
    const float denominator = glm::dot(ray.direction, normal);
    if (std::abs(denominator) < 1e-5f) return false;
    const float t = glm::dot(point - ray.origin, normal) / denominator;
    if (t < 0.0f) return false;
    result = ray.origin + t * ray.direction;
    return true;
}

// Verifica che il punto cliccato appartenga all'oggetto attualmente selezionato.
// Per gli OBJ il Picker restituisce una sotto-mesh rappresentativa del modello.
static bool isCurrentSelection(const Scene&, const GuiLayer& gui, int hit) {
    return hit >= 0 && gui.selected() == hit;
}

void InputController::update(GLFWwindow* window, Camera& camera, Scene& scene,
                             GuiLayer& gui, const Picker& picker,
                             ViewportManager& viewportManager, float dt) {
    InputState& input = state_;
    const bool escapePressed = glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS;
    if (escapePressed && !input.previousEscape) {
        if (input.freeLook) {
            input.freeLook = false;
            input.freeLookMouseReady = false;
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        } else if (input.moving && input.moveTarget) {
            input.moveTarget->position = input.originalPosition;
            input.moveTarget->updateModelMatrix();
            input.moving = false;
            input.moveTarget = nullptr;
            input.moveMode = false;
            input.canPick = false;
        } else if (input.moveMode) {
            input.moveMode = false;
        } else {
            glfwSetWindowShouldClose(window, true);
        }
    }
    input.previousEscape = escapePressed;
    if (escapePressed) return;

    const bool f6 = glfwGetKey(window, GLFW_KEY_F6) == GLFW_PRESS;
    if (f6 && !input.previousF6 && !ImGui::GetIO().WantCaptureKeyboard) {
        // F6 e' disponibile soltanto nella vista singola.
        if (input.freeLook || !viewportManager.fourViews()) {
            input.freeLook = !input.freeLook;
            input.freeLookMouseReady = false;
            input.mouseDown = false;
            input.draggingScene = false;
            input.canPick = false;
            glfwSetInputMode(window, GLFW_CURSOR,
                             input.freeLook ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        }
    }
    input.previousF6 = f6;

    if (input.freeLook) {
        double x = 0.0, y = 0.0;
        glfwGetCursorPos(window, &x, &y);
        if (input.freeLookMouseReady) {
            camera.rotateFreeLook(static_cast<float>(x - input.freeLookLastX),
                                  static_cast<float>(y - input.freeLookLastY), 0.003f);
        }
        input.freeLookLastX = x;
        input.freeLookLastY = y;
        input.freeLookMouseReady = true;
        const float step = 9.0f * dt;
        float forward = 0.0f, right = 0.0f, vertical = 0.0f;
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) forward += step;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) forward -= step;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) right += step;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) right -= step;
        if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) vertical += step;
        if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) vertical -= step;
        camera.moveFreeLook(forward, right, vertical);
        // F5 esce dal Free Look e attiva le quattro viste.
        const bool f5 = glfwGetKey(window, GLFW_KEY_F5) == GLFW_PRESS;
        if (f5 && !input.previousF5) {
            input.freeLook = false;
            input.freeLookMouseReady = false;
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            viewportManager.toggleFourViews(scene);
        }
        input.previousF5 = f5;
        return;
    }
    // ImGui gestisce i click sui propri controlli e sui popup.

    // Verifica se il mouse è utilizzato da ImGui o si trova sopra una sua finestra.

    bool mouseOnGui = ImGui::GetIO().WantCaptureMouse ||
                      ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow);

    // Verifica se ImGui richiede di gestire gli input da tastiera,
    // ad esempio quando l'utente sta scrivendo in un campo di testo
    bool keyboardOnGui = ImGui::GetIO().WantCaptureKeyboard;

    //quando ImGui non richiede di gestire gli input da tastiera
    if (!keyboardOnGui) {
        bool tab = glfwGetKey(window, GLFW_KEY_TAB) == GLFW_PRESS;
        if (tab && !input.previousTab) gui.toggleNavigationMode();
        input.previousTab = tab;
        // F5: alterna vista singola e quattro viewport; un solo cambio per pressione.
        const bool f5 = glfwGetKey(window, GLFW_KEY_F5) == GLFW_PRESS;
        if (f5 && !input.previousF5) viewportManager.toggleFourViews(scene);
        input.previousF5 = f5;
        const bool g = glfwGetKey(window, GLFW_KEY_G) == GLFW_PRESS;
        if (g && !input.previousG && !input.moving) input.moveMode = !input.moveMode;
        input.previousG = g;
        bool space = glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;
        if (space && !input.previousSpace) gui.toggleWireframe();
        input.previousSpace = space;

        if (glfwGetKey(window, GLFW_KEY_1) == GLFW_PRESS) gui.setAxis("X");
        if (glfwGetKey(window, GLFW_KEY_2) == GLFW_PRESS) gui.setAxis("Y");
        if (glfwGetKey(window, GLFW_KEY_3) == GLFW_PRESS) gui.setAxis("Z");
        // Nelle quattro viste, la tastiera muove SOLO la camera panoramica F5.
        // Nella vista singola, il comportamento originale resta invariato.
        if (viewportManager.fourViews()) {
            if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)
                viewportManager.orbitPerspective(-dt, 0);
            if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS)
                viewportManager.orbitPerspective(dt, 0);
            if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
                viewportManager.orbitPerspective(0, dt);
            if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
                viewportManager.orbitPerspective(0, -dt);
            // La citta e' ampia: nella panoramica F5 usiamo una velocita' maggiore.
            const float step = 25.0f * dt;
            if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
                viewportManager.movePerspective(step, 0, 0);
            if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
                viewportManager.movePerspective(-step, 0, 0);
            if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
                viewportManager.movePerspective(0, -step, 0);
            if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
                viewportManager.movePerspective(0, step, 0);
            if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS)
                viewportManager.movePerspective(0, 0, step);
            if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS)
                viewportManager.movePerspective(0, 0, -step);
        } else {
        if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) camera.orbit(-dt, 0);
        if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) camera.orbit(dt, 0);
        if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) camera.orbit(0, dt);
        if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) camera.orbit(0, -dt);
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) camera.moveLocal(5*dt,0,0);
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) camera.moveLocal(-5*dt,0,0);
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) camera.moveLocal(0,-5*dt,0);
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) camera.moveLocal(0,5*dt,0);
        if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) camera.moveLocal(0,0,5*dt);
        if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) camera.moveLocal(0,0,-5*dt);
        }


// TRS sul solo Object selezionato: tutte le sue Instance seguono il movimento.
Transform* target=nullptr;
if (gui.selected()>=0 &&
    static_cast<std::size_t>(gui.selected())<scene.objectCount())
    target=&scene.object(static_cast<std::size_t>(gui.selected()));
if (target && !input.moving) {
    glm::vec3 axis(0.0f);
    if (gui.axis()=="X") axis.x=1;
    else if (gui.axis()=="Z") axis.z=1;
    else axis.y=1;
    bool changed=false;
    if (glfwGetKey(window,GLFW_KEY_T)==GLFW_PRESS) {
        target->position += axis*(3.0f*dt);
        gui.setOperation("Traslazione"); changed=true;
    }
    if (glfwGetKey(window,GLFW_KEY_R)==GLFW_PRESS) {
        target->rotation += axis*glm::degrees(dt);
        gui.setOperation("Rotazione"); changed=true;
    }
    if (glfwGetKey(window,GLFW_KEY_H)==GLFW_PRESS) {
        target->scale *= 1.0f+dt*0.5f;
        gui.setOperation("Scalatura"); changed=true;
    }
    if (changed) target->updateModelMatrix();
}
const bool del=glfwGetKey(window,GLFW_KEY_DELETE)==GLFW_PRESS;
if (del && !input.previousDelete) {
    if (gui.selected()>=0) {
        scene.removeObject(static_cast<std::size_t>(gui.selected()));
        gui.clearSelection();
    }
}
        input.previousDelete = del;
    }

    // Mouse: click breve seleziona, trascinamento con G sposta l'oggetto.
    double x = 0.0, y = 0.0;
    glfwGetCursorPos(window, &x, &y);
    const bool left = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;

    if (left && !input.mouseDown) {
        input.draggingScene = !mouseOnGui;
        input.canPick = !mouseOnGui;
        input.pressedX = x;
        input.pressedY = y;
        // Memorizza la vista in cui e' iniziato il gesto del mouse.
        input.navigationRegionKind = !mouseOnGui
            ? viewportManager.regionAtCursor(window, x, y) : -1;

        // La trasformazione si legge dalla stessa selezione usata dalla GUI.
        const int pressedHit = !mouseOnGui
            ? viewportManager.pickAtCursor(window, scene, camera, picker, x, y)
            : -1;
        // In modalita' G si trascina SOLO l'anchor della selezione corrente.
        // Cliccando un altro anchor si potra' selezionare il nuovo oggetto.
        if (input.moveMode && !mouseOnGui &&
            isCurrentSelection(scene, gui, pressedHit)) {
            Transform* target = nullptr;
            glm::mat3 parentLinear(1.0f);
            glm::vec3 anchor(0.0f);
            MouseRegionRay mouseRay;
            if (selectedTransform(scene, gui, target, parentLinear, anchor) &&
                target && viewportManager.cursorRay(window, camera, x, y, mouseRay)) {
                // Controllo di invertibilita' della trasformazione del padre.
                if (std::abs(glm::determinant(parentLinear)) > 1e-15f) {
                    glm::vec3 normal(0.0f, 1.0f, 0.0f); // Prospettica = XZ
                    if (mouseRay.kind == 0) normal = glm::vec3(0, 0, 1); // XY
                    if (mouseRay.kind == 1) normal = glm::vec3(0, 1, 0); // XZ
                    if (mouseRay.kind == 2) normal = glm::vec3(1, 0, 0); // YZ
                    glm::vec3 hit;
                    // Se in prospettiva il raggio e' parallelo a XZ,
                    // non iniziamo il drag anziche' produrre coordinate instabili.
                    if (rayPlanePoint(mouseRay.ray, anchor, normal, hit)) {
                        input.moving = true;
                        input.moveTarget = target;
                        input.originalPosition = target->position;
                        input.anchorAtPress = anchor;
                        input.grabPoint = hit;
                        input.planeNormal = normal;
                        input.parentToWorld = parentLinear;
                        input.dragRegionKind = mouseRay.kind;
                        input.canPick = false;
                        gui.setOperation("Traslazione mouse");
                    }
                }
            }
        }
    }

    if (input.moving && left && input.moveTarget) {
        MouseRegionRay mouseRay;
        if (viewportManager.cursorRay(window, camera, x, y, mouseRay) &&
            mouseRay.kind == input.dragRegionKind) {
            glm::vec3 hit;
            if (rayPlanePoint(mouseRay.ray, input.anchorAtPress,
                              input.planeNormal, hit)) {
                const glm::vec3 deltaWorld = hit - input.grabPoint;
                // Converte la traslazione nel sistema di riferimento del padre.
                const glm::vec3 deltaLocal =
                    glm::inverse(input.parentToWorld) * deltaWorld;
                // Lo spostamento e' relativo al mouse-down.
                // Aggiorniamo i parametri TRS come nel progetto originale.
                input.moveTarget->position = input.originalPosition + deltaLocal;
                input.moveTarget->updateModelMatrix();
            }
        }
    }

    if (!left && input.mouseDown) {
        if (input.moving) {
            input.moving = false;
            input.moveTarget = nullptr;
            input.canPick = false;
        } else if (input.canPick && !mouseOnGui &&
                   std::abs(x - input.pressedX) < 4.0 &&
                   std::abs(y - input.pressedY) < 4.0) {
            input.pickPending = true;
            input.pickX = x;
            input.pickY = y;
        }
    }

    // Orbita della camera anche quando G (moveMode) e' attivo.
    // Se il drag e' iniziato sull'anchor selezionato, input.moving e' true:
    // in tal caso si sposta l'oggetto e NON si orbita la camera.
    // Un piccolo movimento (< 4 pixel) resta un click per il picking.
    const double dxFromPress = x - input.pressedX;
    const double dyFromPress = y - input.pressedY;
    const bool isMouseDrag =
        dxFromPress * dxFromPress + dyFromPress * dyFromPress >= 16.0;

    if (left && input.mouseDown && input.draggingScene &&
        !input.moving && !mouseOnGui &&
        (gui.navigationMode() || viewportManager.fourViews()) && isMouseDrag) {
        input.canPick = false;
        const float dx = float(x - input.lastX);
        const float dy = float(y - input.lastY);
        if (!viewportManager.fourViews()) {
            camera.orbit(dx * 0.007f, -dy * 0.007f);
        } else if (viewportManager.regionAtCursor(window, x, y) ==
                   input.navigationRegionKind) {
            if (input.navigationRegionKind == 3) {
                // Prospettica F5: orbita la sua camera, non quella principale.
                viewportManager.orbitPerspective(dx * 0.007f, -dy * 0.007f);
            } else if (input.navigationRegionKind >= 0 &&
                       input.navigationRegionKind <= 2) {
                // Ortografiche: trascinando la scena eseguiamo un pan.
                int fw = 0, fh = 0;
                glfwGetFramebufferSize(window, &fw, &fh);
                viewportManager.panOrthographic(input.navigationRegionKind,
                                                dx, dy, fh / 2, fw / 2);
            }
        }
    }

    if (!left) input.draggingScene = false;
    input.mouseDown = left;
    input.lastX = x;
    input.lastY = y;

}

int InputController::updateSelectionAndHover(GLFWwindow* window, Scene& scene,
                                              Camera& camera, GuiLayer& gui,
                                              const Picker& picker,
                                              ViewportManager& viewportManager) {
    InputState& input = state_;

    // Conserva il comportamento del main originale: il click breve
    // viene risolto prima del rendering della scena.
    if (!input.freeLook && input.pickPending) {
        const int selectedIndex = viewportManager.pickAtCursor(
            window, scene, camera, picker, input.pickX, input.pickY);
        gui.setSelected(selectedIndex);
        input.pickPending = false;
    }

    int hoveredIndex = -1;
    double mouseX = 0.0, mouseY = 0.0;
    glfwGetCursorPos(window, &mouseX, &mouseY);
    const bool mouseOnGui = ImGui::GetIO().WantCaptureMouse ||
        ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow);
    if (!input.freeLook && gui.showAnchor() && !mouseOnGui &&
        !input.moving && !input.mouseDown) {
        hoveredIndex = viewportManager.pickAtCursor(
            window, scene, camera, picker, mouseX, mouseY);
    }
    return hoveredIndex;
}

void InputController::drawHoveredLabel(const Scene& scene, int hoveredIndex) {
    if (hoveredIndex < 0 ||
        static_cast<std::size_t>(hoveredIndex) >= scene.objectCount()) return;

    const std::string label = scene.object(
        static_cast<std::size_t>(hoveredIndex)).name;
    const ImVec2 textSize = ImGui::CalcTextSize(label.c_str());
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const ImVec2 cursor = ImGui::GetMousePos();
    const float labelWidth = textSize.x + 18.0f;
    const float labelHeight = textSize.y + 12.0f;
    const float x = std::max(0.0f,
        std::min(cursor.x + 18.0f, display.x - labelWidth));
    const float y = std::max(0.0f,
        std::min(cursor.y + 18.0f, display.y - labelHeight));
    ImDrawList* overlay = ImGui::GetForegroundDrawList();
    overlay->AddRectFilled(ImVec2(x, y),
        ImVec2(x + labelWidth, y + labelHeight),
        IM_COL32(24, 34, 48, 235), 4.0f);
    overlay->AddText(ImVec2(x + 9.0f, y + 6.0f),
        IM_COL32(255, 242, 125, 255), label.c_str());
}
