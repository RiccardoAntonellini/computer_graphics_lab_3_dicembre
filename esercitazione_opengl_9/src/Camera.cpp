#include "Camera.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
glm::mat4 Camera::view() const {
    return glm::lookAt(position,target,up);}
glm::mat4 Camera::projection(float aspect) const {
    return glm::perspective(glm::radians(fovDegrees),aspect,0.1f,600.0f);}
void Camera::orbit(float horizontal,float vertical) {
    glm::vec3 offset=position-target;
    float radius=glm::length(offset);
    float theta=std::atan2(offset.z,offset.x)+horizontal;
    float phi=std::asin(offset.y/radius)+vertical;
    phi=std::clamp(phi,-1.45f,1.45f);
    position=target+radius*glm::vec3(std::cos(phi)*std::cos(theta),std::sin(phi),std::cos(phi)*std::sin(theta));
}
void Camera::zoom(float amount) {
    glm::vec3 offset=position-target;
    float distance=std::clamp(glm::length(offset)+amount,3.0f,80.0f);
    position=target+glm::normalize(offset)*distance;
}
void Camera::moveLocal(float forward, float right, float vertical) {
    glm::vec3 front=glm::normalize(target-position);
    glm::vec3 side=glm::normalize(glm::cross(front,up));
    glm::vec3 movement=front*forward+side*right+up*vertical;
    position+=movement;
    target+=movement;
}

// Free Look: yaw e pitch derivati dall'orientamento corrente.
// Conserviamo la distanza tra position e target, evitando salti quando
// si passa dalla navigazione orbitale a Free Look e viceversa.
void Camera::rotateFreeLook(float deltaX, float deltaY, float sensitivity) {
    glm::vec3 direction = target - position;
    float distance = glm::length(direction);
    if (distance < 1e-5f) { direction = glm::vec3(0, 0, -1); distance = 1.0f; }
    direction /= distance;
    float yaw = std::atan2(direction.z, direction.x);
    float pitch = std::asin(std::clamp(direction.y, -1.0f, 1.0f));
    yaw += deltaX * sensitivity;
    pitch = std::clamp(pitch - deltaY * sensitivity, -1.45f, 1.45f);
    const glm::vec3 front(std::cos(pitch) * std::cos(yaw),
                          std::sin(pitch),
                          std::cos(pitch) * std::sin(yaw));
    target = position + distance * glm::normalize(front);
}

// La locomozione resta parallela al terreno; solo Q/E cambia quota.
void Camera::moveFreeLook(float forward, float right, float vertical) {
    glm::vec3 direction = target - position;
    float horizontalLength = glm::length(glm::vec2(direction.x, direction.z));
    glm::vec3 flatFront = horizontalLength > 1e-5f
        ? glm::vec3(direction.x / horizontalLength, 0.0f,
                    direction.z / horizontalLength)
        : glm::vec3(0, 0, -1);
    glm::vec3 side = glm::normalize(glm::cross(flatFront, glm::vec3(0,1,0)));
    glm::vec3 movement = flatFront * forward + side * right
                       + glm::vec3(0,1,0) * vertical;
    position += movement;
    target += movement;
}
