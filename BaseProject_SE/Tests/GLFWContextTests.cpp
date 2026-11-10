#include "../SimpleGame/Dependencies/glew.h"
#define GLFW_INCLUDE_NONE
#include "../ThirdParty/GLFW/glfw-3.4/include/GLFW/glfw3.h"
#include <cstdio>

int main()
{
    if (!glfwInit())
        return 1;
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_COMPAT_PROFILE);
    GLFWwindow* window = glfwCreateWindow(64, 64, "GLFW context validation", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return 2;
    }
    glfwMakeContextCurrent(window);
    const bool valid = glewInit() == GLEW_OK && glewIsSupported("GL_VERSION_3_3");
    if (valid)
    {
        glfwSwapInterval(0);
        for (int frame = 0; frame < 10; ++frame)
        {
            glfwPollEvents();
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glfwSwapBuffers(window);
        }
        std::printf("PASS: GLFW 3.4 compatibility context, GLEW and 10 swaps; GPU=%s\n", glGetString(GL_RENDERER));
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return valid ? 0 : 3;
}
