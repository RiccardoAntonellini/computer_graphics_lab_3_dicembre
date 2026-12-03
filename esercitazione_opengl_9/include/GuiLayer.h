#pragma once
#include "Scene.h"
#include "TextureLibrary.h"
#include <array>
#include <string>
#include <glm/glm.hpp>
struct GLFWwindow;
class Renderer;

// GUI semplificata: seleziona sempre un Object, non livelli gerarchici diversi.
class GuiLayer {
public:
    GuiLayer(GLFWwindow* window, Scene& scene,
             const std::array<std::size_t,7>& geometryIds, TextureLibrary& textures);
    ~GuiLayer();
    void beginFrame();
    void draw(Renderer& renderer, bool moveMode, bool moving);
    void render();
    const glm::vec4& background() const { return background_; }
    bool wireframe() const { return wireframe_; }
    bool showAnchor() const { return showAnchor_; }
    bool showCubemap() const { return showCubemap_; }
    bool navigationMode() const { return navigationMode_; }
    int selected() const { return selected_; } // indice di Object
    void setSelected(int id) {
        if (selected_ != id) {
            highlightedPart_ = -1;
            partIndex_ = 0;
            selectionTabPending_ = true;
        }
        selected_ = id;
    }
    void clearSelection() {
        selected_ = -1;
        highlightedPart_ = -1;
        partIndex_ = 0;
    }
    // Indice LOCALE dell'Instance evidenziata; -1 = nessuna parte.
    int selectedPart() const { return highlightedPart_; }
    void toggleWireframe() { wireframe_ = !wireframe_; }
    void toggleNavigationMode() { navigationMode_ = !navigationMode_; }
    void setAxis(const std::string& value) { axis_ = value; }
    const std::string& axis() const { return axis_; }
    void setOperation(const std::string& value) { operation_ = value; }
    const std::string& operation() const { return operation_; }
private:
    Scene& scene_;
    TextureLibrary& textures_;
    std::array<std::size_t,7> geometryIds_;
    std::array<int,7> counters_{};
    glm::vec4 background_{0.12f,0.16f,0.22f,1.0f};
    bool wireframe_=false, showAnchor_=true, showCubemap_=false, navigationMode_=false;
    int selected_=-1;
    int type_=0;
    int partIndex_=0;
    int highlightedPart_=-1;
    bool selectionTabPending_=false; // Mostra le parti dopo un click nella scena.
    std::string axis_="Y",operation_="Nessuna";
    char texturePath_[512]{};
    std::shared_ptr<Texture2D> previewTexture_; // Tiene valida la texture della miniatura
    char modelPath_[512]{};
    std::string message_;
    bool normalizeObj_=true;
    bool editTransform(Transform& transform);
    void drawObjectEditor();
    void drawMaterials();
};
