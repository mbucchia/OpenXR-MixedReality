// Copyright (c) Microsoft Corporation.
// Licensed under the MIT License.

#pragma once

#include "XrExtensionDefined.h"

// These reflection macros should be in openxr_reflection.h and automatically generated from xr.xml

#define XR_LIST_FUNCTIONS_OPENXR_FUNCTIONS(_) \
    _(xrEnumerateApiLayerProperties)          \
    _(xrEnumerateInstanceExtensionProperties) \
    _(xrCreateInstance)                       \
    _(xrDestroyInstance)                      \
    _(xrGetInstanceProperties)                \
    _(xrPollEvent)                            \
    _(xrResultToString)                       \
    _(xrStructureTypeToString)                \
    _(xrGetSystem)                            \
    _(xrGetSystemProperties)                  \
    _(xrEnumerateEnvironmentBlendModes)       \
    _(xrCreateSession)                        \
    _(xrDestroySession)                       \
    _(xrEnumerateReferenceSpaces)             \
    _(xrCreateReferenceSpace)                 \
    _(xrGetReferenceSpaceBoundsRect)          \
    _(xrCreateActionSpace)                    \
    _(xrLocateSpace)                          \
    _(xrDestroySpace)                         \
    _(xrEnumerateViewConfigurations)          \
    _(xrGetViewConfigurationProperties)       \
    _(xrEnumerateViewConfigurationViews)      \
    _(xrEnumerateSwapchainFormats)            \
    _(xrCreateSwapchain)                      \
    _(xrDestroySwapchain)                     \
    _(xrEnumerateSwapchainImages)             \
    _(xrAcquireSwapchainImage)                \
    _(xrWaitSwapchainImage)                   \
    _(xrReleaseSwapchainImage)                \
    _(xrBeginSession)                         \
    _(xrEndSession)                           \
    _(xrRequestExitSession)                   \
    _(xrWaitFrame)                            \
    _(xrBeginFrame)                           \
    _(xrEndFrame)                             \
    _(xrLocateViews)                          \
    _(xrStringToPath)                         \
    _(xrPathToString)                         \
    _(xrCreateActionSet)                      \
    _(xrDestroyActionSet)                     \
    _(xrCreateAction)                         \
    _(xrDestroyAction)                        \
    _(xrSuggestInteractionProfileBindings)    \
    _(xrAttachSessionActionSets)              \
    _(xrGetCurrentInteractionProfile)         \
    _(xrGetActionStateBoolean)                \
    _(xrGetActionStateFloat)                  \
    _(xrGetActionStateVector2f)               \
    _(xrGetActionStatePose)                   \
    _(xrSyncActions)                          \
    _(xrEnumerateBoundSourcesForAction)       \
    _(xrGetInputSourceLocalizedName)          \
    _(xrApplyHapticFeedback)                  \
    _(xrStopHapticFeedback)

// clang-format off
#define XR_LIST_FUNCTIONS_OPENXR_EXTENSIONS(_, __)                                                                                  \
    XR_KHR_win32_convert_performance_counter_time_DEFINED(XR_LIST_FUNCTIONS_XR_KHR_win32_convert_performance_counter_time, _, __)   \
    XR_KHR_convert_timespec_time_DEFINED(XR_LIST_FUNCTIONS_XR_KHR_convert_timespec_time, _, __)                                     \
    XR_KHR_D3D11_enable_DEFINED(XR_LIST_FUNCTIONS_XR_KHR_D3D11_enable, _, __)                                                       \
    XR_KHR_D3D12_enable_DEFINED(XR_LIST_FUNCTIONS_XR_KHR_D3D12_enable, _, __)                                                       \
    XR_KHR_visibility_mask_DEFINED(XR_LIST_FUNCTIONS_XR_KHR_visibility_mask, _, __)                                                 \
    XR_EXT_hand_tracking_DEFINED(XR_LIST_FUNCTIONS_XR_EXT_hand_tracking, _, __)                                                     \
    XR_HTCX_vive_tracker_interaction_DEFINED(XR_LIST_FUNCTIONS_XR_HTCX_vive_tracker_interaction, _, __)                             \
    XR_FB_display_refresh_rate_DEFINED(XR_LIST_FUNCTIONS_XR_FB_display_refresh_rate, _, __)                                         \
    XR_META_recommended_layer_resolution_DEFINED(XR_LIST_FUNCTIONS_XR_META_recommended_layer_resolution, _, __)                     \
    XR_META_performance_metrics_DEFINED(XR_LIST_FUNCTIONS_XR_META_performance_metrics, _, __)                                       \
    XR_EXT_render_model_DEFINED(XR_LIST_FUNCTIONS_XR_EXT_render_model, _, __)                                                       \
    XR_EXT_interaction_render_model_DEFINED(XR_LIST_FUNCTIONS_XR_EXT_interaction_render_model, _, __)
// clang-format on
