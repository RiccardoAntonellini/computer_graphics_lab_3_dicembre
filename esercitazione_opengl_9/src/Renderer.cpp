#include "Renderer.h"
#include "Texture2D.h"
#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>

void Renderer::draw(const Scene& scene, const Camera& camera, float aspect,
                    bool wireframe, bool showAnchor, int selected,
                    const glm::mat4* projectionOverride, int hovered,
                    int selectedPart) const {
    const glm::mat4 projection = projectionOverride
        ? *projectionOverride : camera.projection(aspect);
    if (skyboxEnabled_) skybox_.draw(camera.view(), projection);

    shader_.use();
    shader_.setMatrix("uView", camera.view());
    shader_.setMatrix("uProjection", projection);
    shader_.setVec3("uCameraPosition", camera.position);
    shader_.setVec3("uLightPosition", lightPosition_);
    shader_.setInt("uDiffuseTexture", 0);
    glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);
    for (std::size_t o=0; o<scene.objectCount(); ++o) {
        const Object& object = scene.object(o);
        if (!object.visible) continue;
        for (std::size_t p = 0; p < object.instances.size(); ++p) {
            const Instance& part = object.instances[p];
            if (!part.visible) continue;
            const bool highlight = (static_cast<int>(o) == selected &&
                                    static_cast<int>(p) == selectedPart);
            // Le parti OBJ selezionate sono disegnate direttamente in wireframe.
            // Le parti procedurali mantengono il contorno giallo esistente.
            const bool objWireframe = highlight && part.hasImportedMaterial && !wireframe;
            const Material& m = part.material;
            shader_.setMatrix("uModel", scene.worldMatrix(o, part));
            // Primo passaggio: render normale, con i colori scelti nella GUI.
            shader_.setVec3("uObjectColor", part.color);
            shader_.setInt("uUseUniformColor", part.useUniformColor ? 1 : 0);
            const glm::vec3 diffuse = static_cast<int>(o) == hovered
                ? glm::mix(m.diffuseColor, glm::vec3(1.0f, 0.88f, 0.27f), 0.60f)
                : m.diffuseColor;
            shader_.setVec3("uDiffuseColor", diffuse);
            shader_.setVec3("uSpecularColor", m.specularColor);
            shader_.setFloat("uShininess", m.shininess);
            shader_.setInt("uLighting", m.lighting ? 1 : 0);
            shader_.setInt("uShadingMode", m.shadingMode);
            shader_.setVec2("uUvTiling", m.uvTiling);
            const bool textured = m.useTexture &&
                                  static_cast<bool>(m.diffuseTexture);
            shader_.setInt("uUseTexture", textured ? 1 : 0);
            if (textured) m.diffuseTexture->bind(0);
            else { glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, 0); }
            if (objWireframe) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            scene.geometry(part.geometryIndex).draw();
            if (objWireframe) glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

            // Secondo passaggio: contorno wireframe della SOLA parte selezionata.
            // Il materiale della parte resta invariato e immediatamente modificabile.
            if (highlight && !wireframe && !objWireframe) {
                glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
                glEnable(GL_POLYGON_OFFSET_LINE);
                glPolygonOffset(-1.0f, -1.0f);
                glDepthFunc(GL_LEQUAL);
                glDepthMask(GL_FALSE);

                shader_.setVec3("uObjectColor", glm::vec3(1.0f, 0.95f, 0.12f));
                shader_.setVec3("uDiffuseColor", glm::vec3(1.0f));
                shader_.setInt("uUseUniformColor", 1);
                shader_.setInt("uUseTexture", 0);
                shader_.setInt("uLighting", 0);
                scene.geometry(part.geometryIndex).draw();

                glDepthMask(GL_TRUE);
                glDepthFunc(GL_LESS);
                glDisable(GL_POLYGON_OFFSET_LINE);
                glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            }
        }
    }
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    if (showLightMarker_) {
        glm::mat4 marker(1.0f);
        marker = glm::translate(marker, lightPosition_);
        marker = glm::scale(marker, glm::vec3(lightMarkerRadius_));
        shader_.setMatrix("uModel", marker);
        shader_.setVec3("uObjectColor", glm::vec3(1.0f,0.95f,0.12f));
        shader_.setVec3("uDiffuseColor", glm::vec3(1.0f));
        shader_.setVec3("uSpecularColor", glm::vec3(0.0f));
        shader_.setFloat("uShininess", 1.0f);
        shader_.setInt("uUseUniformColor", 1);
        shader_.setInt("uUseTexture", 0);
        shader_.setInt("uLighting", 0);
        shader_.setInt("uShadingMode", 2);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, 0);
        lightMarker_.draw();
    }
    if (!showAnchor) return;

    const GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST);
    GLboolean depthWrite = GL_TRUE;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrite);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    shader_.setVec3("uDiffuseColor", glm::vec3(1.0f));
    shader_.setVec3("uSpecularColor", glm::vec3(0.0f));
    shader_.setInt("uUseUniformColor", 1);
    shader_.setInt("uUseTexture", 0);
    shader_.setInt("uLighting", 0);

    // Una sola ancora per Object, anche quando contiene molte Instance.
    for (std::size_t o=0; o<scene.objectCount(); ++o) {
        glm::vec3 center;
        if (!scene.objectAnchorWorld(o, center)) continue;
        const Object& obj = scene.object(o);
        for (const Instance& part : obj.instances) {
            if (!part.visible || !part.selectable) continue;
            const Geometry& geometry = scene.geometry(part.geometryIndex);
            if (!geometry.hasAnchor()) continue;
            const glm::mat4 M = scene.worldMatrix(o, part);
            const glm::vec3 original = glm::vec3(
                M * glm::vec4(geometry.localAnchor(), 1.0f));
            const glm::mat4 shift = glm::translate(glm::mat4(1.0f), center-original);
            shader_.setMatrix("uModel", shift * M);
            shader_.setVec3("uObjectColor",
                static_cast<int>(o) == hovered ? glm::vec3(1.0f,1.0f,0.1f) :
                static_cast<int>(o) == selected ? glm::vec3(0.1f,0.8f,1.0f) :
                glm::vec3(1.0f,0.55f,0.08f));
            geometry.drawAnchor(anchorSizePixels_);
            break;
        }
    }
    glDepthMask(depthWrite);
    if (depthTest) glEnable(GL_DEPTH_TEST);
    else glDisable(GL_DEPTH_TEST);
}
