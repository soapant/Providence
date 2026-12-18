#version 330

in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 fragPosition;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 viewPos;
uniform vec4 fogColor;
uniform float fogStart;
uniform float fogEnd;

out vec4 finalColor;

void main()
{
    vec4 base = texture(texture0, fragTexCoord) * colDiffuse * fragColor;
    if (base.a < 0.1)
        discard;
    float dist = distance(viewPos, fragPosition);
    float fog = clamp((dist - fogStart) / (fogEnd - fogStart), 0.0, 1.0);
    finalColor = mix(base, fogColor, fog);
}
