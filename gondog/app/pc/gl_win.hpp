#pragma once
// opengl32.dll solo trae OpenGL 1.1: lo demás se le pide al controlador al abrir la ventana.
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>
#define GD_GL(X) X(ActiveTexture, ACTIVETEXTURE) X(AttachShader, ATTACHSHADER) X(BindBuffer, BINDBUFFER) X(BindFramebuffer, BINDFRAMEBUFFER) X(BindVertexArray, BINDVERTEXARRAY) X(BufferData, BUFFERDATA) X(BufferSubData, BUFFERSUBDATA) X(CompileShader, COMPILESHADER) X(CreateProgram, CREATEPROGRAM) X(CreateShader, CREATESHADER) X(DeleteShader, DELETESHADER) X(EnableVertexAttribArray, ENABLEVERTEXATTRIBARRAY) X(FramebufferTexture2D, FRAMEBUFFERTEXTURE2D) X(GenBuffers, GENBUFFERS) X(GenerateMipmap, GENERATEMIPMAP) X(GenFramebuffers, GENFRAMEBUFFERS) X(GenVertexArrays, GENVERTEXARRAYS) X(GetShaderInfoLog, GETSHADERINFOLOG) X(GetShaderiv, GETSHADERIV) X(GetUniformLocation, GETUNIFORMLOCATION) X(LinkProgram, LINKPROGRAM) X(ShaderSource, SHADERSOURCE) X(Uniform1f, UNIFORM1F) X(Uniform1i, UNIFORM1I) X(Uniform2f, UNIFORM2F) X(Uniform4f, UNIFORM4F) X(UseProgram, USEPROGRAM) X(VertexAttribPointer, VERTEXATTRIBPOINTER)
#define X(n, t) extern PFNGL##t##PROC gd_gl##n;
GD_GL(X)
#undef X
#define glActiveTexture gd_glActiveTexture
#define glAttachShader gd_glAttachShader
#define glBindBuffer gd_glBindBuffer
#define glBindFramebuffer gd_glBindFramebuffer
#define glBindVertexArray gd_glBindVertexArray
#define glBufferData gd_glBufferData
#define glBufferSubData gd_glBufferSubData
#define glCompileShader gd_glCompileShader
#define glCreateProgram gd_glCreateProgram
#define glCreateShader gd_glCreateShader
#define glDeleteShader gd_glDeleteShader
#define glEnableVertexAttribArray gd_glEnableVertexAttribArray
#define glFramebufferTexture2D gd_glFramebufferTexture2D
#define glGenBuffers gd_glGenBuffers
#define glGenerateMipmap gd_glGenerateMipmap
#define glGenFramebuffers gd_glGenFramebuffers
#define glGenVertexArrays gd_glGenVertexArrays
#define glGetShaderInfoLog gd_glGetShaderInfoLog
#define glGetShaderiv gd_glGetShaderiv
#define glGetUniformLocation gd_glGetUniformLocation
#define glLinkProgram gd_glLinkProgram
#define glShaderSource gd_glShaderSource
#define glUniform1f gd_glUniform1f
#define glUniform1i gd_glUniform1i
#define glUniform2f gd_glUniform2f
#define glUniform4f gd_glUniform4f
#define glUseProgram gd_glUseProgram
#define glVertexAttribPointer gd_glVertexAttribPointer
bool gd_gl_carga();
