#include "GeneraAmbiente.h"
#include "Scene.h"

#include <glm/glm.hpp>

std::size_t GeneraAmbiente::creaAlbero(
    Scene& scene,
    std::size_t cylinderGeometry,
    std::size_t sphereGeometry)
{ 

    // Qui inizio a creare il contenitore dell'albero
    const std::size_t alberoId = scene.addObject("Albero");

    // di seguito aggiungo le parti dell'albero
    const std::size_t chiomaId = scene.addPart(alberoId, sphereGeometry, "Chioma");
    const std::size_t troncoId = scene.addPart(alberoId, cylinderGeometry, "Tronco");

    // di seguito do la forma all'albero posizionando le varie parti
    scene.object(alberoId).instances[chiomaId].setTRS(
        glm::vec3(0.0f, 3.0f, 0.0f),
        glm::vec3(0.0f),
        glm::vec3(1.0f));

    scene.object(alberoId).instances[troncoId].setTRS(
        glm::vec3(0.0f, 1.0f, 0.0f),
        glm::vec3(0.0f),
        glm::vec3(0.25f, 1.0f, 0.25f));

    // di seguito assegno colori alle varie parti
    auto& tronco = scene.object(alberoId).instances[troncoId];
    tronco.useUniformColor = true;
    tronco.color = glm::vec3(0.48f, 0.29f, 0.14f);

    auto& chioma = scene.object(alberoId).instances[chiomaId];
    chioma.useUniformColor = true;
    chioma.color = glm::vec3(0.12f, 0.53f, 0.25f);


    // infine posiziono l'albero nel mondo
    scene.object(alberoId).setTRS(
        glm::vec3(5.0f, 0.0f, 3.0f),
        glm::vec3(0.0f, 45.0f, 0.0f),
        glm::vec3(1.5f));
    return alberoId;
 
}

std::size_t GeneraAmbiente::creaStrada(
    Scene& scene,
    std::size_t cubeGeometry,
    float larghezza,
    float lunghezza)
{
    const std::size_t stradaId = scene.addObject("Strada");

    const std::size_t pianoId = scene.addPart(stradaId, cubeGeometry, "Asfalto");

    auto& piano = scene.object(stradaId).instances[pianoId];
    piano.color = glm::vec3(0.18f, 0.19f, 0.21f);
    piano.useUniformColor = true;

    piano.setTRS(
        glm::vec3(0.0f, -0.07f, 0.0f),
        glm::vec3(0.0f),
        glm::vec3(larghezza * 0.5f, 0.06f, lunghezza * 0.5f));

    return stradaId;
}

 

std::size_t GeneraAmbiente::creaPalazzo(
    Scene& scene,
    std::size_t cubeGeometry)
{
    //Deve restituire l'id del palazzo 

    return size_t(-1);
}
