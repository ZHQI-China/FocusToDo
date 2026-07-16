#include "app/application.h"

#ifdef _WIN32
#include <windows.h>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    focustodo::Application application;
    return application.run();
}
#else
int main() {
    focustodo::Application application;
    return application.run();
}
#endif
