/*
  Q Light Controller Plus
  geo.frag

  Copyright (c) Eric Arnebäck

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/


FS_IN_ATTRIB vec3 fsNormal;
FS_IN_ATTRIB vec3 fsPos;

uniform vec4 diffuse;
uniform vec4 specular;
uniform float shininess;
uniform int bloom;
uniform vec3 floorGrid;

DECLARE_GBUFFER_OUTPUT

void main()
{
    vec3 color = diffuse.rgb;
    if (floorGrid.z > 0.0 && fsNormal.y > 0.99)
    {
        // Convert world coordinates to grid units from the 2D top-left corner.
        vec2 cell = fsPos.xz / floorGrid.z + floorGrid.xy;
        vec2 width = max(fwidth(cell), vec2(0.0001));
        vec2 distanceToLine = abs(fract(cell + 0.5) - 0.5) / width;
        vec2 lines = (1.0 - smoothstep(vec2(0.0), vec2(1.0), distanceToLine))
                   * (1.0 - smoothstep(vec2(0.1), vec2(0.5), width));
        color *= 1.0 - 0.55 * max(lines.x, lines.y);
    }
    MGL_FRAG_DATA0 = vec4(color, diffuse.a);
    MGL_FRAG_DATA1 = vec4(fsNormal.xyz,  float(bloom) * 3.0);
    MGL_FRAG_DATA2 = vec4(specular.xyz, shininess);
}
