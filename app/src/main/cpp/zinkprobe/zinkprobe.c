#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

static void *open_loader(void) {
    void *lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    if (!lib) lib = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    return lib;
}

int main(void) {
    void *lib = open_loader();
    if (!lib) {
        puts("no-loader");
        return 10;
    }

    PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, "vkGetInstanceProcAddr");
    if (!gipa) {
        puts("no-loader");
        return 10;
    }

    PFN_vkCreateInstance createInstance = (PFN_vkCreateInstance)gipa(NULL, "vkCreateInstance");
    PFN_vkEnumeratePhysicalDevices enumerateDevices = (PFN_vkEnumeratePhysicalDevices)gipa(NULL, "vkEnumeratePhysicalDevices");
    if (!createInstance || !enumerateDevices) {
        puts("no-loader");
        return 10;
    }

    VkApplicationInfo app = {VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "zinkprobe";
    app.applicationVersion = 1;
    app.apiVersion = VK_API_VERSION_1_1;

    VkInstanceCreateInfo info = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    info.pApplicationInfo = &app;

    VkInstance instance = VK_NULL_HANDLE;
    if (createInstance(&info, NULL, &instance) != VK_SUCCESS) {
        puts("no-instance");
        return 9;
    }

    PFN_vkDestroyInstance destroyInstance = (PFN_vkDestroyInstance)gipa(instance, "vkDestroyInstance");

    uint32_t count = 0;
    if (enumerateDevices(instance, &count, NULL) != VK_SUCCESS || count < 1) {
        puts("no-device");
        destroyInstance(instance, NULL);
        return 8;
    }

    VkPhysicalDevice device = VK_NULL_HANDLE;
    count = 1;
    if (enumerateDevices(instance, &count, &device) != VK_SUCCESS || device == VK_NULL_HANDLE) {
        puts("no-device");
        destroyInstance(instance, NULL);
        return 8;
    }

    PFN_vkGetPhysicalDeviceFeatures2 getFeatures2 = (PFN_vkGetPhysicalDeviceFeatures2)gipa(instance, "vkGetPhysicalDeviceFeatures2");
    if (!getFeatures2) getFeatures2 = (PFN_vkGetPhysicalDeviceFeatures2)gipa(instance, "vkGetPhysicalDeviceFeatures2KHR");
    if (!getFeatures2) {
        puts("no-features2");
        destroyInstance(instance, NULL);
        return 7;
    }

    VkPhysicalDeviceRobustness2FeaturesEXT robustness2 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT};
    VkPhysicalDeviceFeatures2 features2 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
    features2.pNext = &robustness2;
    getFeatures2(device, &features2);

    int ok = robustness2.nullDescriptor != VK_FALSE;
    puts(ok ? "ok" : "no-null-descriptor");
    destroyInstance(instance, NULL);
    return ok ? 0 : 1;
}
