#include "GuiLayer.h"
#include "Renderer.h"
#include "ObjLoader.h"
#include "Texture2D.h"
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <glm/common.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <exception>
#include <filesystem>
#include <cstdint>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#pragma comment(lib, "Comdlg32.lib")
#endif

namespace {
#ifdef _WIN32
// Trova una cartella di risorse partendo dalla working directory di VS2022.
// Gestisce sia l'avvio dalla radice del progetto, sia da build/Debug o build/Release.
std::filesystem::path findAssetFolder(const std::string& folderName) {
    std::filesystem::path base = std::filesystem::current_path();
    for (int level = 0; level < 6; ++level) {
        const auto candidate = base / folderName;
        if (std::filesystem::is_directory(candidate))
            return std::filesystem::absolute(candidate);
        if (!base.has_parent_path() || base == base.parent_path()) break;
        base = base.parent_path();
    }
    return {}; // Windows usa la propria cartella predefinita.
}

std::string pickFile(const wchar_t* filter, const wchar_t* ext,
                     const std::string& initialFolder) {
    wchar_t fileName[32768] = L"";
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = GetActiveWindow();
    dialog.lpstrFilter = filter;
    dialog.lpstrFile = fileName;
    dialog.nMaxFile = 32768;
    dialog.lpstrDefExt = ext;

    const std::filesystem::path directory = findAssetFolder(initialFolder);
    const std::wstring directoryW = directory.wstring();
    if (!directory.empty()) dialog.lpstrInitialDir = directoryW.c_str();

    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST |
                   OFN_EXPLORER | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&dialog)) return {};

    const int bytes = WideCharToMultiByte(
        CP_UTF8, 0, fileName, -1, nullptr, 0, nullptr, nullptr);
    if (bytes <= 1) return {};

    std::string result(static_cast<std::size_t>(bytes), '\0');
    if (!WideCharToMultiByte(CP_UTF8, 0, fileName, -1,
                             &result[0], bytes, nullptr, nullptr)) return {};
    result.pop_back();
    return result;
}
#endif
bool copyPath(char* dst, std::size_t capacity, const std::string& value) {
    if (value.empty() || value.size() >= capacity) return false;
    std::copy(value.begin(), value.end(), dst);
    dst[value.size()]='\0';
    return true;
}
}
GuiLayer::GuiLayer(GLFWwindow* window, Scene& scene,
                   const std::array<std::size_t,7>& geometryIds, TextureLibrary& textures)
    : scene_(scene), textures_(textures), geometryIds_(geometryIds) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
#ifdef _WIN32
    ImGui::GetIO().Fonts->AddFontFromFileTTF("C:/Windows/Fonts/segoeui.ttf", 19.0f);
#endif
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");
}
GuiLayer::~GuiLayer() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}
void GuiLayer::beginFrame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}
void GuiLayer::render() {
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}
bool GuiLayer::editTransform(Transform& t) {
    // Come nel progetto precedente: tre righe modificano direttamente TRS.
    // La matrice e' aggiornata solo quando cambiano i parametri.
    bool changed = ImGui::DragFloat3("Traslazione (X,Y,Z)", &t.position.x, 0.05f);
    changed |= ImGui::DragFloat3("Rotazione XYZ (gradi)", &t.rotation.x, 0.5f);
    if (ImGui::DragFloat3("Scala (X,Y,Z)", &t.scale.x, 0.02f)) {
        t.scale = glm::max(t.scale, glm::vec3(0.001f));
        changed = true;
    }
    if (changed) t.updateModelMatrix();

    if (ImGui::TreeNode("Matrice di modellazione 4x4")) {
        for (int r = 0; r < 4; ++r)
            ImGui::Text("% .3f  % .3f  % .3f  % .3f",
                        t.modelMatrix[0][r], t.modelMatrix[1][r],
                        t.modelMatrix[2][r], t.modelMatrix[3][r]);
        ImGui::TreePop();
    }
    return changed;
}
void GuiLayer::drawObjectEditor() {
    // Non mostriamo piu' l'elenco completo di tutti gli Object.
    // L'Object viene scelto con il picking nella viewport.
    if (selected_ < 0 ||
        static_cast<std::size_t>(selected_) >= scene_.objectCount()) {
        ImGui::TextWrapped("Clicca un oggetto nella scena per vedere le sue parti.");
    }
    if (ImGui::CollapsingHeader("Crea o importa nuovi oggetti")) {
    ImGui::SeparatorText("Aggiungi primitiva");
    const char* names[]={"Cubo","Piano","Piramide","Sfera","Toro","Cilindro","Cono"};
    ImGui::Combo("Geometria",&type_,names,7);
    if (ImGui::Button("Aggiungi oggetto")) {
        const std::string name=std::string(names[type_])+" "+std::to_string(++counters_[type_]);
        const std::size_t id=scene_.addInstance(geometryIds_[type_],name);
        // TRS globale sull'Object, materiale e geometria sull'Instance.
        Object& createdObject = scene_.object(scene_.ownerOf(id));
        createdObject.position = glm::vec3(0,1,0);
        createdObject.updateModelMatrix();
        scene_.centerObjectPivot(scene_.ownerOf(id));
        Instance& part = scene_.instance(id);
        part.material.lighting=true;
        part.material.shadingMode=2;
        setSelected(static_cast<int>(scene_.objectCount()-1));
        partIndex_=0;
    }
    ImGui::SeparatorText("Importazione OBJ");
    ImGui::InputText("Percorso OBJ",modelPath_,sizeof(modelPath_));
#ifdef _WIN32
    ImGui::SameLine();
    if (ImGui::Button("Sfoglia OBJ")) {
        const wchar_t filter[]=L"OBJ (*.obj)\0*.obj\0Tutti (*.*)\0*.*\0";
        if (!copyPath(modelPath_,sizeof(modelPath_),pickFile(filter,L"obj","models")))
            message_="File non selezionato o percorso troppo lungo";
    }
#endif
    ImGui::Checkbox("Normalizza",&normalizeObj_);
    if (ImGui::Button("Importa OBJ")) {
        try {
            if (!modelPath_[0]) throw std::runtime_error("Selezionare un file OBJ");
            const std::size_t before=scene_.objectCount();
            ObjLoader::loadInto(scene_, textures_, modelPath_, normalizeObj_);
            if (scene_.objectCount()>before) setSelected(static_cast<int>(before));
            message_="Importazione completata";
        } catch (const std::exception& e) { message_=e.what(); }
    }
    }
    if (selected_<0 || static_cast<std::size_t>(selected_)>=scene_.objectCount()) return;
    Object& obj=scene_.object(static_cast<std::size_t>(selected_));
    ImGui::SeparatorText("Object selezionato");
    ImGui::Text("%s: %d mesh",obj.name.c_str(),static_cast<int>(obj.instances.size()));
    ImGui::Checkbox("Visibile##object",&obj.visible);
    ImGui::Checkbox("Selezionabile##object",&obj.selectable);
    editTransform(obj);
    ImGui::Text("Pivot locale: %.2f, %.2f, %.2f",
                obj.pivot.x, obj.pivot.y, obj.pivot.z);
    if (ImGui::Button("Centra pivot sulla geometria")) {
        if (!scene_.centerObjectPivot(static_cast<std::size_t>(selected_)))
            message_ = "Impossibile calcolare il pivot: geometria non disponibile";
    }
    ImGui::SeparatorText("Parti dell'oggetto");
    for (std::size_t k=0; k<obj.instances.size(); ++k) {
        ImGui::PushID(static_cast<int>(k));
        if (ImGui::Selectable(obj.instances[k].name.c_str(),
                              highlightedPart_ == static_cast<int>(k))) {
            partIndex_ = static_cast<int>(k);
            highlightedPart_ = static_cast<int>(k);
        }
        ImGui::PopID();
    }
    if (!obj.instances.empty()) {
        partIndex_=std::min(partIndex_,static_cast<int>(obj.instances.size()-1));
        ImGui::SeparatorText("Trasformazione della parte");
        Instance& part=obj.instances[static_cast<std::size_t>(partIndex_)];
        ImGui::PushID("PartTransform");
        ImGui::Checkbox("Visibile",&part.visible);
        editTransform(part);
        ImGui::PopID();
    }
    if (ImGui::Button("Elimina Object completo")) {
        scene_.removeObject(static_cast<std::size_t>(selected_));
        clearSelection();
        partIndex_=0;
    }
}
void GuiLayer::drawMaterials() {
    if (selected_<0 || static_cast<std::size_t>(selected_)>=scene_.objectCount()) {
        ImGui::TextWrapped("Clicca un oggetto nella scena per modificarne il materiale.");
        return;
    }
    Object& obj=scene_.object(static_cast<std::size_t>(selected_));
    if (obj.instances.empty()) return;
    partIndex_=std::min(partIndex_,static_cast<int>(obj.instances.size()-1));
    Instance& part=obj.instances[static_cast<std::size_t>(partIndex_)];
    ImGui::Text("Materiale di %s",part.name.c_str());
    ImGui::Checkbox("Colore uniforme",&part.useUniformColor);
    ImGui::ColorEdit3("Colore istanza",&part.color.x);
    Material& m=part.material;
    ImGui::Checkbox("Illuminazione",&m.lighting);
    const char* modes[]={"Flat","Gouraud","Phong"};
    ImGui::Combo("Shading",&m.shadingMode,modes,3);
    ImGui::ColorEdit3("Diffuso",&m.diffuseColor.x);
    ImGui::ColorEdit3("Speculare",&m.specularColor.x);
    ImGui::SliderFloat("Shininess",&m.shininess,1.0f,256.0f);
    ImGui::DragFloat2("Ripetizione UV",&m.uvTiling.x,0.05f,0.1f,40.0f);
    m.uvTiling=glm::clamp(m.uvTiling,glm::vec2(0.1f),glm::vec2(40.0f));
    ImGui::Checkbox("Usa texture",&m.useTexture);
    ImGui::InputText("Texture PNG/JPG",texturePath_,sizeof(texturePath_));
#ifdef _WIN32
    ImGui::SameLine();
    if (ImGui::Button("Sfoglia texture")) {
        const wchar_t filter[]=L"Immagini (*.png;*.jpg)\0*.png;*.jpg;*.jpeg\0Tutti (*.*)\0*.*\0";
        const std::string chosen = pickFile(filter, L"png", "textures");
        if (!chosen.empty()) {
            if (copyPath(texturePath_, sizeof(texturePath_), chosen)) {
                try {
                    // Visualizza la texture prima di applicarla al materiale.
                    previewTexture_ = textures_.load(chosen);
                    message_ = "Texture selezionata: premere Carica texture per applicarla";
                } catch (const std::exception& e) {
                    previewTexture_.reset();
                    message_ = e.what();
                }
            } else {
                previewTexture_.reset();
                message_ = "Percorso texture troppo lungo";
            }
        }
    }
#endif
    if (previewTexture_) {
        ImGui::TextUnformatted("Anteprima texture selezionata:");
        // Le coordinate UV verticali compensano il flip in stb_image.
        ImGui::Image((ImTextureID)(intptr_t)previewTexture_->id(),
                     ImVec2(160.0f, 160.0f),
                     ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
    }
    if (ImGui::Button("Carica texture")) {
        try {
            if (!texturePath_[0]) throw std::runtime_error("Selezionare una texture");
            m.diffuseTexture=textures_.load(texturePath_);
            previewTexture_ = m.diffuseTexture;
            m.useTexture=true;
            m.diffuseColor=glm::vec3(1);
            message_="Texture caricata";
        } catch (const std::exception& e) { message_=e.what(); }
    }
    ImGui::SameLine();
    if (ImGui::Button("Rimuovi texture")) {
        m.diffuseTexture.reset();
        m.useTexture=false;
    }
    if (part.hasImportedMaterial && ImGui::Button("Ripristina MTL")) {
        m=part.importedMaterial;
        part.useUniformColor=false;
        part.color=glm::vec3(1);
    }
    if (part.hasOriginalProceduralMaterial && ImGui::Button("Ripristina materiale originale")) {
        m=part.originalProceduralMaterial;
        part.color=part.originalProceduralColor;
        part.useUniformColor=part.originalProceduralUseUniformColor;
    }
    if (ImGui::Button("Applica materiale a tutte le parti")) {
        for (auto& other : obj.instances) other.material=m;
    }
}
void GuiLayer::draw(Renderer& renderer, bool moveMode, bool moving) {
    ImGui::SetNextWindowSize(ImVec2(435,700),ImGuiCond_FirstUseEver);
    ImGui::Begin("Scena 3D - Object e Instance");
    if (ImGui::BeginTabBar("Pannelli")) {
        if (ImGui::BeginTabItem("Scena")) {
            ImGui::ColorEdit4("Sfondo",&background_.x);
            ImGui::Checkbox("Wireframe",&wireframe_);
            ImGui::Checkbox("Mostra anchor",&showAnchor_);
            float anchorPixels = renderer.anchorSizePixels();
            if (ImGui::SliderFloat("Dimensione anchor (pixel)", &anchorPixels, 3.0f, 35.0f, "%.0f"))
                renderer.setAnchorSizePixels(anchorPixels);
            ImGui::Checkbox("Skybox",&showCubemap_);
            ImGui::Checkbox("Navigazione mouse",&navigationMode_);
            ImGui::SeparatorText("Luce");
            glm::vec3 p=renderer.lightPosition();
            if (ImGui::DragFloat3("Posizione luce",&p.x,0.1f)) renderer.setLightPosition(p);
            bool marker=renderer.showLightMarker();
            if (ImGui::Checkbox("Mostra marcatore",&marker)) renderer.setShowLightMarker(marker);
            float radius=renderer.lightMarkerRadius();
            if (ImGui::SliderFloat("Raggio marcatore",&radius,0.05f,1.5f))
                renderer.setLightMarkerRadius(radius);
            ImGui::Separator();
            ImGui::Text("G: %s",moveMode?"ATTIVO":"spostamento");
            if (moving) ImGui::TextUnformatted("Trascinamento in corso");
            ImGui::TextWrapped("F5: quattro viste; TAB: navigazione; 1/2/3: assi; T/R/H: TRS; G + mouse: sposta; ESC: annulla.");
            ImGui::EndTabItem();
        }
        // Dopo il picking apriamo automaticamente la scheda delle parti.
        const ImGuiTabItemFlags objectTabFlags = selectionTabPending_
            ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
        if (ImGui::BeginTabItem("Oggetti", nullptr, objectTabFlags)) {
            drawObjectEditor();
            ImGui::EndTabItem();
        }
        selectionTabPending_ = false;
        if (ImGui::BeginTabItem("Materiali")) { drawMaterials(); ImGui::EndTabItem(); }
        ImGui::EndTabBar();
    }
    if (!message_.empty()) ImGui::TextWrapped("%s",message_.c_str());
    ImGui::Text("Operazione: %s | asse %s",operation_.c_str(),axis_.c_str());
    ImGui::End();
}
