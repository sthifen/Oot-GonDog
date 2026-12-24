#pragma once
#ifdef __SWITCH__
#include <glad/glad.h>
#else
#define GL_GLEXT_PROTOTYPES 1
#include <GL/gl.h>
#include <GL/glext.h>
#endif
