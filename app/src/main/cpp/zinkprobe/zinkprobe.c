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
    if (!createInstance) {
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
    PFN_vkEnumeratePhysicalDevices enumerateDevices =
            (PFN_vkEnumeratePhysicalDevices)gipa(instance, "vkEnumeratePhysicalDevices");
    if (!enumerateDevices) {
        puts("no-instance");
        destroyInstance(instance, NULL);
        return 9;
    }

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

    PFN_vkGetPhysicalDeviceFeatures2 getFeatures2 =
            (PFN_vkGetPhysicalDeviceFeatures2)gipa(instance, "vkGetPhysicalDeviceFeatures2");
    if (!getFeatures2)
        getFeatures2 = (PFN_vkGetPhysicalDeviceFeatures2)gipa(instance, "vkGetPhysicalDeviceFeatures2KHR");
    if (!getFeatures2) {
        puts("no-features2");
        destroyInstance(instance, NULL);
        return 7;
    }

    VkPhysicalDeviceRobustness2FeaturesEXT robustness2 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT};
    VkPhysicalDeviceCustomBorderColorFeaturesEXT borderColor = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CUSTOM_BORDER_COLOR_FEATURES_EXT};
    VkPhysicalDeviceLineRasterizationFeaturesEXT lineRasterization = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LINE_RASTERIZATION_FEATURES_EXT};
    VkPhysicalDeviceFeatures2 features2 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
    features2.pNext = &robustness2;
    robustness2.pNext = &borderColor;
    borderColor.pNext = &lineRasterization;
    getFeatures2(device, &features2);

    int missing = 0;
    if (!robustness2.nullDescriptor) {
        puts("nullDescriptor");
        missing = 1;
    }
    if (!features2.features.logicOp) {
        puts("logicOp");
        missing = 1;
    }
    if (!borderColor.customBorderColors) {
        puts("customBorderColors");
        missing = 1;
    }
    if (!lineRasterization.bresenhamLines) {
        puts("lineRasterization");
        missing = 1;
    }

    if (!missing) {
        PFN_vkCreateDevice createDevice = (PFN_vkCreateDevice)gipa(instance, "vkCreateDevice");
        if (!createDevice) {
            puts("no-instance");
            destroyInstance(instance, NULL);
            return 9;
        }

        VkDeviceQueueCreateInfo queueInfo = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        float priority = 1.0f;
        queueInfo.queueFamilyIndex = 0;
        queueInfo.queueCount = 1;
        queueInfo.pQueuePriorities = &priority;

        VkPhysicalDeviceFeatures enabled = {0};
        enabled.logicOp = VK_TRUE;

        VkDeviceCreateInfo deviceInfo = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        deviceInfo.queueCreateInfoCount = 1;
        deviceInfo.pQueueCreateInfos = &queueInfo;
        deviceInfo.pEnabledFeatures = &enabled;
        deviceInfo.pNext = &robustness2;

        VkDevice vkDevice = VK_NULL_HANDLE;
        VkResult created = createDevice(device, &deviceInfo, NULL, &vkDevice);
        if (created != VK_SUCCESS) {
            puts("no-device-create");
            destroyInstance(instance, NULL);
            return 6;
        }

        PFN_vkDestroyDevice destroyDevice = (PFN_vkDestroyDevice)gipa(instance, "vkDestroyDevice");
        if (destroyDevice && vkDevice != VK_NULL_HANDLE) destroyDevice(vkDevice, NULL);

        puts("ok");
        destroyInstance(instance, NULL);
        return 0;
    }

    destroyInstance(instance, NULL);
    return 1;
}
