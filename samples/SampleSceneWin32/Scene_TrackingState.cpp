// Copyright (c) Microsoft Corporation.
// Licensed under the MIT License.

#include "pch.h"
#include <XrUtility/XrToString.h>
#include <XrUtility/XrSide.h>
#include <XrUtility/XrString.h>
#include <XrSceneLib/PbrModelObject.h>
#include <XrSceneLib/TextTexture.h>
#include <XrSceneLib/Scene.h>
#include <XrSceneLib/ProjectionLayer.h>
#include <XrSceneLib/CompositionLayers.h>

using namespace xr::math;
using namespace std::chrono;
using namespace std::chrono_literals;

namespace {

    //
    // This sample displays the state of head tracking and controller/hand tracking into HMD view in front of user.
    // The head tracking state is done by observing the VIEW reference space and
    // the controller/hand tracking state is done by observing the left/right hand grip pose space.
    // https://www.khronos.org/registry/OpenXR/specs/1.0/html/xrspec.html#XrSpaceLocationFlagBits
    //
    struct TrackingStateScene : public engine::Scene {
        TrackingStateScene(engine::Context& context, engine::ProjectionLayers& projectionLayers)
            : Scene(context)
            , m_projectionLayers(projectionLayers) {
            sample::ActionSet& actionSet = ActionContext().CreateActionSet("tracking_state_action_set", "Tracking state action set");
            const std::vector<std::string> subactionPathBothHands = {"/user/hand/right", "/user/hand/left"};
            m_gripSpaceAction = actionSet.CreateAction("grip_pose", "Grip Pose", XR_ACTION_TYPE_POSE_INPUT, subactionPathBothHands);

            ActionContext().SuggestInteractionProfileBindings("/interaction_profiles/khr/simple_controller",
                                                              {
                                                                  {m_gripSpaceAction, "/user/hand/left/input/grip/pose"},
                                                                  {m_gripSpaceAction, "/user/hand/right/input/grip/pose"},
                                                              });

            ActionContext().SuggestInteractionProfileBindings("/interaction_profiles/oculus/touch_controller",
                                                              {
                                                                  {m_gripSpaceAction, "/user/hand/left/input/grip/pose"},
                                                                  {m_gripSpaceAction, "/user/hand/right/input/grip/pose"},
                                                              });

            ActionContext().SuggestInteractionProfileBindings("/interaction_profiles/microsoft/motion_controller",
                                                              {
                                                                  {m_gripSpaceAction, "/user/hand/left/input/grip/pose"},
                                                                  {m_gripSpaceAction, "/user/hand/right/input/grip/pose"},
                                                              });

            if (context.Extensions.SupportsHPMixedRealityController) {
                ActionContext().SuggestInteractionProfileBindings("/interaction_profiles/hp/mixed_reality_controller",
                                                                  {
                                                                      {m_gripSpaceAction, "/user/hand/left/input/grip/pose"},
                                                                      {m_gripSpaceAction, "/user/hand/right/input/grip/pose"},
                                                                  });
            }

            if (context.Extensions.SupportsValveFrameController) {
                ActionContext().SuggestInteractionProfileBindings("/interaction_profiles/valve/frame_controller_valve",
                                                                  {
                                                                      {m_gripSpaceAction, "/user/hand/left/input/grip/pose"},
                                                                      {m_gripSpaceAction, "/user/hand/right/input/grip/pose"},
                                                                  });
            }

            XrActionSpaceCreateInfo spaceCreateInfo{XR_TYPE_ACTION_SPACE_CREATE_INFO};
            spaceCreateInfo.poseInActionSpace = Pose::Identity();
            spaceCreateInfo.action = m_gripSpaceAction;

            for (auto side : {xr::Side::Left, xr::Side::Right}) {
                spaceCreateInfo.subactionPath = side == xr::Side::Left ? m_context.Instance.LeftHandPath : m_context.Instance.RightHandPath;
                CHECK_XRCMD(xrCreateActionSpace(m_context.Session.Handle, &spaceCreateInfo, m_gripSpace[side].Put(xrDestroySpace)));

                const float offset = side == xr::Side::Left ? -0.5f : 0.5f;
                AddTextBlock(m_handTextBlock[side], Pose::Translation({offset, 0, -1.0f}), {0.4f, 0.4f}, {256, 256});
            }

            // Add text block for head/view reference space
            {
                // Tall and wide enough to fit the headset stats, including runtimes that report many performance counters.
                AddTextBlock(m_headTextBlock, Pose::Translation({0, -0.2f, -1.2f}), {0.6f, 1.2f}, {384, 384});
                m_headPath = xr::StringToPath(m_context.Instance.Handle, "/user/head");

                XrReferenceSpaceCreateInfo createInfo{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
                createInfo.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW;
                createInfo.poseInReferenceSpace = Pose::Identity();
                CHECK_XRCMD(xrCreateReferenceSpace(m_context.Session.Handle, &createInfo, m_viewSpace.Put(xrDestroySpace)));
            }

            if (context.Extensions.SupportsPerformanceMetrics) {
                // Counters are only reported while metrics are enabled; any failure shows up when querying them.
                XrPerformanceMetricsStateMETA state{XR_TYPE_PERFORMANCE_METRICS_STATE_META};
                state.enabled = XR_TRUE;
                xrSetPerformanceMetricsStateMETA(m_context.Session.Handle, &state);

                uint32_t count = 0;
                m_perfCounterEnumerateResult = xrEnumeratePerformanceMetricsCounterPathsMETA(m_context.Instance.Handle, 0, &count, nullptr);
                if (XR_SUCCEEDED(m_perfCounterEnumerateResult)) {
                    m_perfCounterPaths.resize(count);
                    m_perfCounterEnumerateResult = xrEnumeratePerformanceMetricsCounterPathsMETA(
                        m_context.Instance.Handle, count, &count, m_perfCounterPaths.data());
                    m_perfCounterPaths.resize(count);
                }
                if (XR_FAILED(m_perfCounterEnumerateResult)) {
                    m_perfCounterPaths.clear();
                }

                const std::string prefix = "/perfmetrics_meta/";
                for (XrPath path : m_perfCounterPaths) {
                    std::string name = xr::PathToString(m_context.Instance.Handle, path);
                    if (name.rfind(prefix, 0) == 0) {
                        name = name.substr(prefix.size());
                    }
                    m_perfCounterNames.push_back(name);
                }
            }
        }

        void OnUpdate(const engine::FrameTime& frameTime) override {
            XrSpaceLocation location = {XR_TYPE_SPACE_LOCATION};
            XrSpaceVelocity velocity = {XR_TYPE_SPACE_VELOCITY};
            location.next = &velocity;

            // Update each hand's grip pose and tracking state
            for (auto side : {xr::Side::Left, xr::Side::Right}) {
                CHECK_XRCMD(xrLocateSpace(m_gripSpace[side].Get(), m_context.AppSpace, frameTime.PredictedDisplayTime, &location));

                fmt::memory_buffer buffer;
                fmt::format_to(fmt::appender(buffer),
                               "{} hand tracking\n{}/input/grip/pose\n\n",
                               side == xr::Side::Left ? "Left" : "Right",
                               side == xr::Side::Left ? "/user/hand/left" : "/user/hand/right");
                FormatTrackingState(buffer, location.locationFlags, velocity.velocityFlags);

                XrActionStateGetInfo getInfo{XR_TYPE_ACTION_STATE_GET_INFO};
                getInfo.action = m_gripSpaceAction;
                getInfo.subactionPath = side == xr::Side::Left ? m_context.Instance.LeftHandPath : m_context.Instance.RightHandPath;
                XrActionStatePose poseState{XR_TYPE_ACTION_STATE_POSE};
                CHECK_XRCMD(xrGetActionStatePose(m_context.Session.Handle, &getInfo, &poseState));

                fmt::format_to(fmt::appender(buffer), "poseState.IsActive={}\n", poseState.isActive);
                FormatBatteryState(buffer, getInfo.subactionPath);
                UpdateTextBlock(m_handTextBlock[side], fmt::to_string(buffer).c_str());
            }

            // Update VIEW reference space and inspect if head tracking state
            {
                CHECK_XRCMD(xrLocateSpace(m_viewSpace.Get(), m_context.AppSpace, frameTime.PredictedDisplayTime, &location));

                fmt::memory_buffer buffer;
                fmt::format_to(fmt::appender(buffer), "Headset\n\n");
                FormatTrackingState(buffer, location.locationFlags, velocity.velocityFlags);
                FormatBatteryState(buffer, m_headPath);
                FormatUserPresence(buffer);
                FormatRefreshRates(buffer);
                FormatViewResolution(buffer);
                FormatLayerResolution(buffer, frameTime);
                FormatPerformanceMetrics(buffer);
                UpdateTextBlock(m_headTextBlock, fmt::to_string(buffer).c_str());
            }
        }

        // The session can emit this event while the scene is inactive, so it is tracked regardless of visibility.
        void OnEvent(const XrEventDataBuffer& eventData) override {
            if (auto* presenceChanged = xr::event_cast<XrEventDataUserPresenceChangedEXT>(&eventData)) {
                if (presenceChanged->session == m_context.Session.Handle) {
                    m_isUserPresent = presenceChanged->isUserPresent == XR_TRUE;
                    m_userPresenceEventCount++;
                }
            }
            if (xr::event_cast<XrEventDataDisplayRefreshRateChangedFB>(&eventData)) {
                m_refreshRateEventCount++;
            }
            if (auto* viewsChanged = xr::event_cast<XrEventDataViewConfigurationViewsChangedEXT>(&eventData)) {
                if (viewsChanged->viewConfigurationType == m_context.Session.PrimaryViewConfigurationType) {
                    m_viewsChangedEventCount++;
                }
            }
        }

        // return 0 and 1 to print shorter string inline
        template <typename FlagsT>
        uint32_t TestBit(FlagsT flags, FlagsT bit) {
            return (flags & bit) == bit ? 1 : 0;
        }

        void FormatTrackingState(fmt::memory_buffer& buffer, XrSpaceLocationFlags locationFlags, XrSpaceVelocityFlags velocityFlags) {
            fmt::format_to(fmt::appender(buffer),
                           "Pose Tracked: p={}, o={}\n",
                           TestBit(locationFlags, XR_SPACE_LOCATION_POSITION_TRACKED_BIT),
                           TestBit(locationFlags, XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT));
            fmt::format_to(fmt::appender(buffer),
                           "Pose Valid : p={}, o={}\n",
                           TestBit(locationFlags, XR_SPACE_LOCATION_POSITION_VALID_BIT),
                           TestBit(locationFlags, XR_SPACE_LOCATION_ORIENTATION_VALID_BIT));
            fmt::format_to(fmt::appender(buffer),
                           "Velocity Valid: lv={}, av={}\n",
                           TestBit(velocityFlags, XR_SPACE_VELOCITY_LINEAR_VALID_BIT),
                           TestBit(velocityFlags, XR_SPACE_VELOCITY_ANGULAR_VALID_BIT));
        }

        void FormatBatteryState(fmt::memory_buffer& buffer, XrPath topLevelUserPath) {
            if (!m_context.Extensions.SupportsBatteryStateDisplay) {
                fmt::format_to(fmt::appender(buffer), "\nBattery: extension not enabled\n");
                return;
            }

            XrBatteryStateDisplayEXT battery{XR_TYPE_BATTERY_STATE_DISPLAY_EXT};
            XrInteractionProfileState state{XR_TYPE_INTERACTION_PROFILE_STATE};
            state.next = &battery;
            // Not using CHECK_XRCMD so that runtime errors show up in the overlay instead of aborting.
            const XrResult result = xrGetCurrentInteractionProfile(m_context.Session.Handle, topLevelUserPath, &state);
            if (XR_FAILED(result)) {
                fmt::format_to(fmt::appender(buffer), "\nBattery: {}\n", xr::ToCString(result));
                return;
            }
            if (state.interactionProfile == XR_NULL_PATH) {
                fmt::format_to(fmt::appender(buffer), "\nBattery: no interaction profile\n");
                return;
            }

            fmt::format_to(fmt::appender(buffer),
                           "\nBattery: valid={} chg={} plug={} nobat={}\n",
                           TestBit(battery.stateFlags, XR_BATTERY_STATE_DISPLAY_STATE_VALID_BIT_EXT),
                           TestBit(battery.stateFlags, XR_BATTERY_STATE_DISPLAY_STATE_CHARGING_BIT_EXT),
                           TestBit(battery.stateFlags, XR_BATTERY_STATE_DISPLAY_STATE_PLUGGED_IN_BIT_EXT),
                           TestBit(battery.stateFlags, XR_BATTERY_STATE_DISPLAY_STATE_NO_BATTERY_BIT_EXT));
            fmt::format_to(fmt::appender(buffer), "Battery level: {:.0f}%\n", battery.batteryLevel * 100.0f);
        }

        void FormatUserPresence(fmt::memory_buffer& buffer) {
            if (!m_context.Extensions.SupportsUserPresence) {
                fmt::format_to(fmt::appender(buffer), "\nUser presence: extension not enabled\n");
                return;
            }

            fmt::format_to(fmt::appender(buffer),
                           "\nUser presence: supported={}\n",
                           m_context.System.UserPresenceProperties.supportsUserPresence ? 1 : 0);
            if (m_userPresenceEventCount == 0) {
                fmt::format_to(fmt::appender(buffer), "present=? (no event yet)\n");
            } else {
                fmt::format_to(fmt::appender(buffer), "present={} (events={})\n", m_isUserPresent ? 1 : 0, m_userPresenceEventCount);
            }
        }

        void FormatRefreshRates(fmt::memory_buffer& buffer) {
            if (!m_context.Extensions.SupportsDisplayRefreshRate) {
                fmt::format_to(fmt::appender(buffer), "\nRefresh rate: extension not enabled\n");
                return;
            }

            float currentRate = 0;
            XrResult result = xrGetDisplayRefreshRateFB(m_context.Session.Handle, &currentRate);
            if (XR_FAILED(result)) {
                fmt::format_to(fmt::appender(buffer), "\nRefresh rate: {}\n", xr::ToCString(result));
            } else {
                fmt::format_to(fmt::appender(buffer), "\nRefresh rate: {:.1f} Hz (events={})\n", currentRate, m_refreshRateEventCount);
            }

            uint32_t count = 0;
            std::vector<float> rates;
            result = xrEnumerateDisplayRefreshRatesFB(m_context.Session.Handle, 0, &count, nullptr);
            if (XR_SUCCEEDED(result)) {
                rates.resize(count);
                result = xrEnumerateDisplayRefreshRatesFB(m_context.Session.Handle, count, &count, rates.data());
                rates.resize(count);
            }
            if (XR_FAILED(result)) {
                fmt::format_to(fmt::appender(buffer), "Available: {}\n", xr::ToCString(result));
            } else {
                fmt::format_to(fmt::appender(buffer), "Available: {:.1f} Hz\n", fmt::join(rates, ", "));
            }
        }

        void FormatViewResolution(fmt::memory_buffer& buffer) {
            const XrInstance instance = m_context.Instance.Handle;
            const XrSystemId systemId = m_context.System.Id;
            const XrViewConfigurationType viewConfigType = m_context.Session.PrimaryViewConfigurationType;

            uint32_t count = 0;
            std::vector<XrViewConfigurationView> views;
            XrResult result = xrEnumerateViewConfigurationViews(instance, systemId, viewConfigType, 0, &count, nullptr);
            if (XR_SUCCEEDED(result)) {
                views.resize(count, {XR_TYPE_VIEW_CONFIGURATION_VIEW});
                result = xrEnumerateViewConfigurationViews(instance, systemId, viewConfigType, count, &count, views.data());
                views.resize(count);
            }
            if (XR_FAILED(result)) {
                fmt::format_to(fmt::appender(buffer), "\nRecommended resolution: {}\n", xr::ToCString(result));
                return;
            }

            fmt::format_to(fmt::appender(buffer), "\nRecommended resolution:\n");
            if (m_context.Extensions.SupportsViewConfigurationViewsChange) {
                fmt::format_to(fmt::appender(buffer), "  views changed events={}\n", m_viewsChangedEventCount);
            } else {
                fmt::format_to(fmt::appender(buffer), "  views change: extension not enabled\n");
            }
            for (uint32_t i = 0; i < views.size(); i++) {
                fmt::format_to(fmt::appender(buffer),
                               "  view {}: {}x{}\n",
                               i,
                               views[i].recommendedImageRectWidth,
                               views[i].recommendedImageRectHeight);
            }
        }

        void FormatLayerResolution(fmt::memory_buffer& buffer, const engine::FrameTime& frameTime) {
            if (!m_context.Extensions.SupportsRecommendedLayerResolution) {
                fmt::format_to(fmt::appender(buffer), "Recommended layer: extension not enabled\n");
                return;
            }

            // Holding the layers lock keeps the render thread from recreating swapchains while the query uses them.
            bool queried = false;
            bool hasRenderedFrame = false;
            XrResult result = XR_SUCCESS;
            XrRecommendedLayerResolutionMETA resolution{XR_TYPE_RECOMMENDED_LAYER_RESOLUTION_META};
            m_projectionLayers.ForEachLayerWithLock([&](engine::ProjectionLayer& projectionLayer) {
                if (queried) {
                    return;
                }
                queried = true;

                // Uses the views from the last rendered frame, since the query needs a layer the app would actually submit.
                const auto& projectionViews = projectionLayer.ProjectionViews();
                if (projectionViews.empty() || projectionViews[0].subImage.swapchain == XR_NULL_HANDLE) {
                    return;
                }
                hasRenderedFrame = true;

                engine::CompositionLayers layers;
                engine::AppendProjectionLayer(layers, &projectionLayer, m_context.Session.PrimaryViewConfigurationType);

                XrRecommendedLayerResolutionGetInfoMETA info{XR_TYPE_RECOMMENDED_LAYER_RESOLUTION_GET_INFO_META};
                info.layer = layers.LayerData()[0];
                info.predictedDisplayTime = frameTime.PredictedDisplayTime;
                result = xrGetRecommendedLayerResolutionMETA(m_context.Session.Handle, &info, &resolution);
            });

            if (!queried) {
                fmt::format_to(fmt::appender(buffer), "Recommended layer: no projection layer\n");
            } else if (!hasRenderedFrame) {
                fmt::format_to(fmt::appender(buffer), "Recommended layer: no frame rendered yet\n");
            } else if (XR_FAILED(result)) {
                fmt::format_to(fmt::appender(buffer), "Recommended layer: {}\n", xr::ToCString(result));
            } else if (!resolution.isValid) {
                fmt::format_to(fmt::appender(buffer), "Recommended layer: not valid\n");
            } else {
                fmt::format_to(fmt::appender(buffer),
                               "Recommended layer: {}x{}\n",
                               resolution.recommendedImageDimensions.width,
                               resolution.recommendedImageDimensions.height);
            }
        }

        void FormatPerformanceMetrics(fmt::memory_buffer& buffer) {
            if (!m_context.Extensions.SupportsPerformanceMetrics) {
                fmt::format_to(fmt::appender(buffer), "\nPerformance metrics: extension not enabled\n");
                return;
            }
            if (XR_FAILED(m_perfCounterEnumerateResult)) {
                fmt::format_to(fmt::appender(buffer), "\nPerformance metrics: {}\n", xr::ToCString(m_perfCounterEnumerateResult));
                return;
            }

            fmt::format_to(fmt::appender(buffer), "\nPerformance metrics: {} counters\n", m_perfCounterPaths.size());
            for (size_t i = 0; i < m_perfCounterPaths.size(); i++) {
                XrPerformanceMetricsCounterMETA counter{XR_TYPE_PERFORMANCE_METRICS_COUNTER_META};
                const XrResult result = xrQueryPerformanceMetricsCounterMETA(m_context.Session.Handle, m_perfCounterPaths[i], &counter);
                const std::string& name = m_perfCounterNames[i];
                const char* unit = UnitSuffix(counter.counterUnit);
                if (XR_FAILED(result)) {
                    fmt::format_to(fmt::appender(buffer), "  {}: {}\n", name, xr::ToCString(result));
                } else if (counter.counterFlags & XR_PERFORMANCE_METRICS_COUNTER_FLOAT_VALUE_VALID_BIT_META) {
                    fmt::format_to(fmt::appender(buffer), "  {}: {:.2f}{}\n", name, counter.floatValue, unit);
                } else if (counter.counterFlags & XR_PERFORMANCE_METRICS_COUNTER_UINT_VALUE_VALID_BIT_META) {
                    fmt::format_to(fmt::appender(buffer), "  {}: {}{}\n", name, counter.uintValue, unit);
                } else {
                    fmt::format_to(fmt::appender(buffer), "  {}: n/a\n", name);
                }
            }
        }

        static const char* UnitSuffix(XrPerformanceMetricsCounterUnitMETA unit) {
            switch (unit) {
            case XR_PERFORMANCE_METRICS_COUNTER_UNIT_PERCENTAGE_META:
                return "%";
            case XR_PERFORMANCE_METRICS_COUNTER_UNIT_MILLISECONDS_META:
                return " ms";
            case XR_PERFORMANCE_METRICS_COUNTER_UNIT_BYTES_META:
                return " B";
            case XR_PERFORMANCE_METRICS_COUNTER_UNIT_HERTZ_META:
                return " Hz";
            default:
                return "";
            }
        }

    private:
        struct TextBlock {
            std::string Text;
            std::unique_ptr<engine::TextTexture> TextTexture;
            std::shared_ptr<engine::PbrModelObject> Object;
        };

        void AddTextBlock(TextBlock& textBlock, const XrPosef& center, const XrExtent2Df& size, const XrExtent2Di& pixelSize) {
            uint32_t pixelWidth = pixelSize.width;
            uint32_t pixelHeight = (uint32_t)std::floor(size.height * pixelWidth / size.width); // Keep texture aspect ratio

            textBlock.TextTexture = std::make_unique<engine::TextTexture>(m_context, GetTextInfo(pixelWidth, pixelHeight));
            textBlock.TextTexture->Draw(textBlock.Text.c_str());

            const auto material = textBlock.TextTexture->CreatePbrMaterial(m_context.PbrResources);
            textBlock.Object = AddObject(engine::CreateQuad(m_context.PbrResources, {size.width, size.height}, material));
            textBlock.Object->Pose() = center;
        }

        void UpdateTextBlock(TextBlock& textBlock, const char* text) {
            if (strcmp(textBlock.Text.c_str(), text) != 0) {
                textBlock.Text = text;
                textBlock.TextTexture->Draw(textBlock.Text.c_str());
                const auto material = textBlock.TextTexture->CreatePbrMaterial(m_context.PbrResources);
                textBlock.Object->GetModel()->GetPrimitive(0).SetMaterial(material);
            }
        }

        static engine::TextTextureInfo GetTextInfo(uint32_t pixelWidth, uint32_t pixelHeight) {
            engine::TextTextureInfo textInfo(pixelWidth, pixelHeight); // pixels
            textInfo.Margin = 5;                                       // pixels
            textInfo.FontSize = 16.0f;                                 // DPI
            textInfo.Foreground = Pbr::RGBA::White;
            textInfo.Background = Pbr::FromSRGB(DirectX::Colors::DarkSlateBlue);
            textInfo.TextAlignment = DWRITE_TEXT_ALIGNMENT_LEADING;
            textInfo.ParagraphAlignment = DWRITE_PARAGRAPH_ALIGNMENT_NEAR;
            return textInfo;
        }

    private:
        engine::ProjectionLayers& m_projectionLayers;
        xr::SpaceHandle m_viewSpace;
        XrPath m_headPath{XR_NULL_PATH};
        bool m_isUserPresent{false};
        uint32_t m_userPresenceEventCount{0};
        uint32_t m_refreshRateEventCount{0};
        uint32_t m_viewsChangedEventCount{0};
        XrResult m_perfCounterEnumerateResult{XR_SUCCESS};
        std::vector<XrPath> m_perfCounterPaths;
        std::vector<std::string> m_perfCounterNames;
        xr::SpaceHandle m_gripSpace[xr::Side::Count];
        XrAction m_gripSpaceAction{};

        TextBlock m_headTextBlock;
        TextBlock m_handTextBlock[xr::Side::Count];
    };

} // namespace

std::unique_ptr<engine::Scene> TryCreateTrackingStateScene(engine::Context& context, engine::ProjectionLayers& projectionLayers) {
    return std::make_unique<TrackingStateScene>(context, projectionLayers);
}
