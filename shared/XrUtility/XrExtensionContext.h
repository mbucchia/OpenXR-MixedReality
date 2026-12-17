// Copyright (c) Microsoft Corporation.
// Licensed under the MIT License.

#pragma once

#include "XrEnumerate.h"

// Steam Frame controller interaction profile (vendor extension, not in the OpenXR registry headers).
// https://partner.steamgames.com/doc/steamhardware/steamframe/input
#ifndef XR_VALVE_FRAME_CONTROLLER_INTERACTION_EXTENSION_NAME
#define XR_VALVE_FRAME_CONTROLLER_INTERACTION_EXTENSION_NAME "XR_VALVE_frame_controller_interaction"
#endif

namespace xr {
    struct ExtensionContext {
        bool SupportsD3D11{false};
        bool SupportsD3D12{false};
        bool SupportsDepthInfo{false};
        bool SupportsVisibilityMask{false};
        bool SupportsHandInteraction{false};
        bool SupportsEyeGazeInteraction{false};
        bool SupportsHandJointTracking{false};
        bool SupportsSecondaryViewConfiguration{false};
        bool SupportsAppContainer{false};
        bool SupportsColorScaleBias{false};
        bool SupportsPalmPose{false};
        bool SupportsViveTrackers{false};
        bool SupportsValveFrameController{false};
        bool SupportsHPMixedRealityController{false};
        bool SupportsBatteryStateDisplay{false};
        bool SupportsUserPresence{false};
        bool SupportsDisplayRefreshRate{false};
        bool SupportsRecommendedLayerResolution{false};
        bool SupportsPerformanceMetrics{false};
        bool SupportsViewConfigurationViewsChange{false};
        bool SupportsHandTrackingDataSource{false};
        bool SupportsHandTrackingAim{false};
        bool SupportsCylinderLayer{false};
        bool SupportsRenderModel{false};
        bool SupportsInteractionRenderModel{false};

        std::vector<const char*> EnabledExtensions;

        inline bool IsEnabled(const char* extensionName) const {
            const auto it = std::find_if(
                EnabledExtensions.begin(), EnabledExtensions.end(), [&extensionName](auto&& i) { return 0 == strcmp(i, extensionName); });
            return it != EnabledExtensions.end();
        }
    };

    inline ExtensionContext CreateExtensionContext(const std::vector<const char*>& requestedExtensions) {
        const std::vector<XrExtensionProperties> runtimeSupportedExtensions = xr::EnumerateInstanceExtensionProperties();

        // Filter requested extensions to make sure enabled extensions are supported by current runtime
        xr::ExtensionContext extensions{};
        for (auto& requestedExtension : requestedExtensions) {
            for (const auto& supportedExtension : runtimeSupportedExtensions) {
                if (strcmp(supportedExtension.extensionName, requestedExtension) == 0) {
                    extensions.EnabledExtensions.push_back(requestedExtension);
                    break;
                }
            }
        }

        // Record enabled extensions in extension context as bool for easy usage.
#ifdef XR_USE_GRAPHICS_API_D3D11
        extensions.SupportsD3D11 = extensions.IsEnabled(XR_KHR_D3D11_ENABLE_EXTENSION_NAME);
#endif
#ifdef XR_USE_GRAPHICS_API_D3D12
        extensions.SupportsD3D12 = extensions.IsEnabled(XR_KHR_D3D12_ENABLE_EXTENSION_NAME);
#endif
#ifdef XR_USE_PLATFORM_WIN32
        extensions.SupportsAppContainer = extensions.IsEnabled(XR_EXT_WIN32_APPCONTAINER_COMPATIBLE_EXTENSION_NAME);
#endif
        extensions.SupportsDepthInfo = extensions.IsEnabled(XR_KHR_COMPOSITION_LAYER_DEPTH_EXTENSION_NAME);
        extensions.SupportsVisibilityMask = extensions.IsEnabled(XR_KHR_VISIBILITY_MASK_EXTENSION_NAME);
        extensions.SupportsHandInteraction = extensions.IsEnabled(XR_EXT_HAND_INTERACTION_EXTENSION_NAME);
        extensions.SupportsEyeGazeInteraction = extensions.IsEnabled(XR_EXT_EYE_GAZE_INTERACTION_EXTENSION_NAME);
        extensions.SupportsSecondaryViewConfiguration = extensions.IsEnabled(XR_MSFT_SECONDARY_VIEW_CONFIGURATION_EXTENSION_NAME);
        extensions.SupportsHandJointTracking = extensions.IsEnabled(XR_EXT_HAND_TRACKING_EXTENSION_NAME);
        extensions.SupportsColorScaleBias = extensions.IsEnabled(XR_KHR_COMPOSITION_LAYER_COLOR_SCALE_BIAS_EXTENSION_NAME);
        extensions.SupportsPalmPose = extensions.IsEnabled(XR_EXT_PALM_POSE_EXTENSION_NAME);
        extensions.SupportsViveTrackers = extensions.IsEnabled(XR_HTCX_VIVE_TRACKER_INTERACTION_EXTENSION_NAME);
        extensions.SupportsValveFrameController = extensions.IsEnabled(XR_VALVE_FRAME_CONTROLLER_INTERACTION_EXTENSION_NAME);
        extensions.SupportsHPMixedRealityController = extensions.IsEnabled(XR_EXT_HP_MIXED_REALITY_CONTROLLER_EXTENSION_NAME);
        extensions.SupportsBatteryStateDisplay = extensions.IsEnabled(XR_EXT_INTERACTION_PROFILE_BATTERY_STATE_DISPLAY_EXTENSION_NAME);
        extensions.SupportsUserPresence = extensions.IsEnabled(XR_EXT_USER_PRESENCE_EXTENSION_NAME);
        extensions.SupportsDisplayRefreshRate = extensions.IsEnabled(XR_FB_DISPLAY_REFRESH_RATE_EXTENSION_NAME);
        extensions.SupportsRecommendedLayerResolution = extensions.IsEnabled(XR_META_RECOMMENDED_LAYER_RESOLUTION_EXTENSION_NAME);
        extensions.SupportsPerformanceMetrics = extensions.IsEnabled(XR_META_PERFORMANCE_METRICS_EXTENSION_NAME);
        extensions.SupportsViewConfigurationViewsChange = extensions.IsEnabled(XR_EXT_VIEW_CONFIGURATION_VIEWS_CHANGE_EXTENSION_NAME);
        extensions.SupportsHandTrackingDataSource = extensions.IsEnabled(XR_EXT_HAND_TRACKING_DATA_SOURCE_EXTENSION_NAME);
        extensions.SupportsHandTrackingAim = extensions.IsEnabled(XR_FB_HAND_TRACKING_AIM_EXTENSION_NAME);
        extensions.SupportsCylinderLayer = extensions.IsEnabled(XR_KHR_COMPOSITION_LAYER_CYLINDER_EXTENSION_NAME);
        extensions.SupportsRenderModel = extensions.IsEnabled(XR_EXT_RENDER_MODEL_EXTENSION_NAME);
        extensions.SupportsInteractionRenderModel = extensions.IsEnabled(XR_EXT_INTERACTION_RENDER_MODEL_EXTENSION_NAME);

        return extensions;
    }
} // namespace xr

