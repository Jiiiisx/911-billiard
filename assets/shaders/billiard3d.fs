#version 330

in vec3 fragPosition;
in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 fragNormal;

uniform sampler2D texture0;
uniform vec4 colDiffuse;

uniform vec3 viewPos;
uniform vec3 lightPos;
uniform float shininess;
uniform float specStrength;

out vec4 finalColor;

void main()
{
    vec4 texel = texture(texture0, fragTexCoord);
    vec3 baseCol = texel.rgb * colDiffuse.rgb * fragColor.rgb;

    vec3 N = normalize(fragNormal);
    vec3 L = normalize(lightPos - fragPosition);
    vec3 V = normalize(viewPos - fragPosition);
    vec3 H = normalize(L + V);

    /* Soft overhead pub lamp falloff */
    float dist = length(lightPos - fragPosition);
    float atten = 1.0 / (1.0 + 0.045 * dist * dist);

    /* Hemisphere ambient so undersides stay warm, not pitch black */
    float hemi = 0.5 + 0.5 * N.y;
    vec3 ambient = mix(vec3(0.30, 0.24, 0.19), vec3(0.50, 0.48, 0.44), hemi) * baseCol;

    float diff = max(dot(N, L), 0.0);
    vec3 diffuse = diff * baseCol * vec3(1.0, 0.97, 0.90) * 0.72 * atten;

    float spec = pow(max(dot(N, H), 0.0), max(shininess, 2.0));
    vec3 specular = spec * specStrength * vec3(1.0, 0.98, 0.92) * atten;

    vec3 color = ambient + diffuse + specular;
    finalColor = vec4(color, texel.a * colDiffuse.a);
}
