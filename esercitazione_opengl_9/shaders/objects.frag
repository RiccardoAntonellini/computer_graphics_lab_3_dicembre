
#version 330 core

// ============================================================
// 1. DATI INTERPOLATI DAL VERTEX SHADER
// ============================================================

in vec4 vertexColor;
in vec2 vUV;

in vec3 vNormal;
in vec3 vWorldPosition;

in float vGouraudDiffuse;
in vec3 vGouraudSpecular;
in vec3 vGouraudColor;


// Colore finale del frammento.
out vec4 FragColor;


// ============================================================
// 2. PARAMETRI DEL MATERIALE
// ============================================================

uniform vec3 uObjectColor;
uniform int uUseUniformColor;

uniform vec3 uDiffuseColor;
uniform vec3 uSpecularColor;
uniform float uShininess;


// ============================================================
// 3. PARAMETRI DELLA TEXTURE
// ============================================================

uniform int uUseTexture;
uniform sampler2D uDiffuseTexture;

// Numero di ripetizioni lungo U e V.
uniform vec2 uUvTiling;


// ============================================================
// 4. PARAMETRI DI ILLUMINAZIONE
// ============================================================

uniform int uLighting;

// 0 = Flat
// 1 = Gouraud
// 2 = Phong
uniform int uShadingMode;

uniform vec3 uCameraPosition;
uniform vec3 uLightPosition;


void main()
{
    // ========================================================
    // A. DETERMINAZIONE DEL COLORE DI BASE
    // ========================================================

    // Si sceglie tra il colore uniforme dell'oggetto
    // e quello interpolato dai colori dei vertici.
    vec4 base;

    if (uUseUniformColor != 0)
    {
        base = vec4(uObjectColor, vertexColor.a);
    }
    else
    {
        base = vertexColor;
    }

    // Il colore diffuso del materiale modula il colore.
    base.rgb *= uDiffuseColor;


    // ========================================================
    // B. APPLICAZIONE DELLA TEXTURE
    // ========================================================

    if (uUseTexture != 0)
    {
        // Ripetizione della texture lungo U e V.
        vec2 uv = vUV * uUvTiling;

        // Campionamento della texture.
        vec4 texColor = texture(uDiffuseTexture, uv);

        // Modulazione del colore di base.
        base *= texColor;
    }


    // ========================================================
    // C. MATERIALE SENZA ILLUMINAZIONE
    // ========================================================

    if (uLighting == 0)
    {
        FragColor = base;
        return;
    }


    // ========================================================
    // D. INIZIALIZZAZIONE DEI CONTRIBUTI LUMINOSI
    // ========================================================

    float lightFactor = 1.0;
    vec3 specularColor = vec3(0.0);


    // ========================================================
    // E. SHADING DI GOURAUD
    // ========================================================

    if (uShadingMode == 1)
    {
        // I contributi sono stati calcolati ai vertici.
        // Qui vengono utilizzati i valori interpolati
        // dalla GPU durante la rasterizzazione.

        lightFactor = vGouraudDiffuse;

        specularColor = vGouraudSpecular;
    }
    else
    {
        // ====================================================
        // F. SHADING FLAT O PHONG
        // ====================================================

        // Normale interpolata e rinormalizzata.
        vec3 N = normalize(vNormal);

        if (uShadingMode == 0)
        {
            // FLAT:
            // normale geometrica ricavata dalle derivate
            // della posizione mondiale sul triangolo.
            N = normalize(
                cross(
                    dFdx(vWorldPosition),
                    dFdy(vWorldPosition)
                )
            );

            // Allineamento al verso delle normali del modello.
            if (dot(N, vNormal) < 0.0)
                N = -N;
        }

        // Per Phong viene usata la normale interpolata.
        // Per Flat viene usata quella geometrica.


        // ====================================================
        // G. DIREZIONI DELLA LUCE E DELL'OSSERVATORE
        // ====================================================

        // Dal frammento verso la luce.
        vec3 L = normalize(
            uLightPosition - vWorldPosition
        );

        // Dal frammento verso la camera.
        vec3 V = normalize(
            uCameraPosition - vWorldPosition
        );

        // Direzione della riflessione ideale.
        vec3 R = reflect(-L, N);


        // ====================================================
        // H. CONTRIBUTO DIFFUSO
        // ====================================================

        float lambert = max(dot(N, L), 0.0);


        // ====================================================
        // I. CONTRIBUTO SPECULARE
        // ====================================================

        float specular = 0.0;

        if (lambert > 0.0)
        {
            float cosAlpha = max(dot(R, V), 0.0);

            specular = pow(
                cosAlpha,
                max(uShininess, 1.0)
            );
        }


        // ====================================================
        // L. COMPOSIZIONE DELL'ILLUMINAZIONE
        // ====================================================

        const float ambientIntensity  = 0.18;
        const float diffuseIntensity  = 0.82;
        const float specularIntensity = 0.40;

        // Luce ambientale + luce diffusa.
        lightFactor =
            ambientIntensity +
            diffuseIntensity * lambert;

        // Riflessione speculare.
        specularColor =
            specularIntensity *
            uSpecularColor *
            specular;
    }


    // ========================================================
    // M. COLORE FINALE
    // ========================================================

    vec3 finalColor =
        base.rgb * lightFactor +
        specularColor;

    FragColor = vec4(finalColor, base.a);
}

