/*
  Q Light Controller Plus
  miniaudio_impl.c

  Copyright (c) Massimo Callegari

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

/* Single compilation unit for the bundled miniaudio and stb_vorbis libraries.
   The stb_vorbis declarations must come before the miniaudio implementation
   to enable the Ogg Vorbis support. Its implementation must come after */
#define STB_VORBIS_HEADER_ONLY
#include "miniaudio/stb_vorbis.c"

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio/miniaudio.h"

#undef STB_VORBIS_HEADER_ONLY
#include "miniaudio/stb_vorbis.c"
