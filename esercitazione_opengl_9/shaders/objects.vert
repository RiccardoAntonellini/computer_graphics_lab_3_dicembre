
#version 330 core

// ============================================================
// 1. ATTRIBUTI DEI VERTICI
//    Ricevuti dai VBO associati al VAO.
// ============================================================

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec4 aColor;
layout(location = 2) in vec3 aNormal;
layout(location = 3) in vec2 aTexCoord;


// ============================================================
// 2. MATRICI DI TRASFORMAZIONE
// ============================================================

uniform mat4 uModel;       // Sistema locale -> mondo
uniform mat4 uView;        // Mondo -> camera
uniform mat4 uProjection;  // Camera -> clipping


// ============================================================
// 3. PARAMETRI DI ILLUMINAZIONE E MATERIALE
// ============================================================

uniform vec3 uLightPosition;
uniform vec3 uCameraPosition;

uniform vec3 uSpecularColor;
uniform float uShininess;

uniform vec3 uObjectColor;
uniform int uUseUniformColor;


// ============================================================
// 4. DATI IN USCITA VERSO IL FRAGMENT SHADER
// ============================================================

out vec4 vertexColor;
out vec2 vUV;

out vec3 vNormal;
out vec3 vWorldPosition;

// Risultati dell'illuminazione di Gouraud.
out float vGouraudDiffuse;
out vec3 vGouraudSpecular;
out vec3 vGouraudColor;


void main()
{
    // ========================================================
    // A. TRASFORMAZIONE DELLA POSIZIONE
    // ========================================================

    // Posizione del vertice nel sistema mondiale.
    vec4 world = uModel * vec4(aPosition, 1.0);

    // Posizione finale nello spazio di clipping.
    gl_Position = uProjection * uView * world;

    // La posizione mondiale servira' per l'illuminazione.
    vWorldPosition = world.xyz;


    // ========================================================
    // B. COLORE E COORDINATE DI TEXTURE
    // ========================================================

    vertexColor = aColor;

    // Le coordinate UV saranno interpolate sui triangoli.
    vUV = aTexCoord;


    // ========================================================
    // C. TRASFORMAZIONE DELLA NORMALE
    // ========================================================

    // La normale deve rimanere perpendicolare alla superficie.
    // La normal matrix gestisce anche scale non uniformi.
    mat3 normalMatrix =
        transpose(inverse(mat3(uModel)));

    // Normale nel sistema mondiale.
    vec3 N = normalize(normalMatrix * aNormal);

    // Passaggio al fragment shader.
    vNormal = N;


    // ========================================================
    // D. DIREZIONI NECESSARIE PER L'ILLUMINAZIONE
    // ========================================================

    // Direzione dal vertice verso la luce.
    vec3 L = normalize(uLightPosition - world.xyz);

    // Direzione dal vertice verso la camera.
    vec3 V = normalize(uCameraPosition - world.xyz);

    // Direzione della riflessione ideale.
    // reflect() richiede la direzione incidente -L.
    vec3 R = reflect(-L, N);


    // ========================================================
    // E. CONTRIBUTO DIFFUSO - LEGGE DI LAMBERT
    // ========================================================

    // N e L sono normalizzati:
    // dot(N,L) = cos(theta).
    //
    // Il massimo con zero elimina la luce diretta
    // sulle superfici rivolte dalla parte opposta.

    float lambert = max(dot(N, L), 0.0);


    // ========================================================
    // F. CONTRIBUTO SPECULARE - MODELLO DI PHONG
    // ========================================================

    float specular = 0.0;

    // Il riflesso speculare e' valutato solo quando
    // la superficie e' illuminata direttamente.
    if (lambert > 0.0)
    {
        float cosAlpha = max(dot(R, V), 0.0);

        specular = pow(
            cosAlpha,
            max(uShininess, 1.0)
        );
    }


    // ========================================================
    // G. COMPOSIZIONE DEI CONTRIBUTI PER GOURAUD
    // ========================================================

    // Parametri empirici dell'intensita' luminosa.
    const float ambientIntensity  = 0.18;
    const float diffuseIntensity  = 0.82;
    const float specularIntensity = 0.40;

    // Contributi ambientale e diffuso.
    vGouraudDiffuse =
        ambientIntensity +
        diffuseIntensity * lambert;

    // Contributo speculare.
    vGouraudSpecular =
        specularIntensity *
        uSpecularColor *
        specular;

    // Colore di base associato al vertice.
    // Determina il colore di base da utilizzare
// per il calcolo dell'illuminazione di Gouraud.

    if (uUseUniformColor != 0)
    {
        // Utilizza il colore uniforme assegnato all'oggetto.
        // Tutti i vertici ricevono lo stesso colore.
        vGouraudColor = uObjectColor;
    }
    else
    {
        // Utilizza il colore associato al singolo vertice,
        // ricevuto dal VBO dei colori.
        vGouraudColor = aColor.rgb;
    }
}
