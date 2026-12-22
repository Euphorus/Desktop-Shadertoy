#pragma once

//the vertex shader: draws one big DORITO, hehehehe
inline constexpr const char* zVertexSource = R"(#version 330 core
void main()
{
	vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
	gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

//These the Shader inputs just like Shadertoy
inline constexpr const char* zFragmentHeader = R"(#version 330 core
uniform vec3  iResolution;
uniform float iTime;
uniform float iTimeDelta;
uniform int   iFrame;
uniform vec4  iMouse;
out vec4 FragColor;
#line 1
)";

//Yes this is where the real magic happens: Fragment Playground
inline constexpr const char* zDefaultUserCode = R"(
//...this is where you type the shader idea you just had at 3am!!!
void mainImage( out vec4 fragColor, in vec2 fragCoord )
{
    // Normalized pixel coordinates (from 0 to 1)
    vec2 uv = fragCoord/iResolution.xy;
    // Time varying pixel color
    vec3 col = 0.5 + 0.5*cos(iTime+uv.xyx+vec3(0,2,4));
    // Output to screen
    fragColor = vec4(col,1.0);
}
)";


//The shader shown when the app starts
inline constexpr const char* zFragFooter = R"(
void main()
{
	vec4 col = vec4(0.0, 0.0, 0.0, 1.0);
	mainImage(col, gl_FragCoord.xy);
	FragColor = vec4(col.rgb, 1.0);
}
)";