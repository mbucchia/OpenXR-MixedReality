// Copyright (c) Microsoft Corporation.
// Licensed under the MIT License.

#include "pch.h"
#include <XrSceneLib/PbrModelObject.h>
#include <XrSceneLib/TextTexture.h>
#include <XrSceneLib/Scene.h>

using namespace DirectX;
using namespace xr::math;

namespace {

    //
    // This sample displays hand tracking inputs appears as joint axes.
    //
    struct HandTrackingScene : public engine::Scene {
        HandTrackingScene(engine::Context& context)
            : Scene(context) {
            sample::ActionSet& actionSet = ActionContext().CreateActionSet("hand_tracking_scene_actions", "Hand Tracking Scene Actions");

            m_motionRangeModeChangeAction = actionSet.CreateAction(
                "motion_range_mode_change_action", "Motion Range Mode Change Action", XR_ACTION_TYPE_BOOLEAN_INPUT, {});
            m_dataSourceModeChangeAction = actionSet.CreateAction(
                "data_source_mode_change_action", "Data Source Mode Change Action", XR_ACTION_TYPE_BOOLEAN_INPUT, {});

            ActionContext().SuggestInteractionProfileBindings("/interaction_profiles/khr/simple_controller",
                                                              {
                                                                  {m_motionRangeModeChangeAction, "/user/hand/right/input/select/click"},
                                                                  {m_motionRangeModeChangeAction, "/user/hand/left/input/select/click"},
                                                              });

            ActionContext().SuggestInteractionProfileBindings("/interaction_profiles/oculus/touch_controller",
                                                              {
                                                                  {m_motionRangeModeChangeAction, "/user/hand/left/input/x/click"},
                                                                  {m_dataSourceModeChangeAction, "/user/hand/right/input/a/click"},
                                                              });

            ActionContext().SuggestInteractionProfileBindings("/interaction_profiles/microsoft/motion_controller",
                                                              {
                                                                  {m_motionRangeModeChangeAction, "/user/hand/left/input/trackpad/click"},
                                                                  {m_dataSourceModeChangeAction, "/user/hand/right/input/trackpad/click"},
                                                              });

            if (context.Extensions.SupportsHPMixedRealityController) {
                ActionContext().SuggestInteractionProfileBindings("/interaction_profiles/hp/mixed_reality_controller",
                                                                  {
                                                                      {m_motionRangeModeChangeAction, "/user/hand/left/input/x/click"},
                                                                      {m_dataSourceModeChangeAction, "/user/hand/right/input/a/click"},
                                                                  });
            }

            if (context.Extensions.SupportsValveFrameController) {
                ActionContext().SuggestInteractionProfileBindings("/interaction_profiles/valve/frame_controller_valve",
                                                                  {
                                                                        {m_motionRangeModeChangeAction, "/user/hand/right/input/x/click"},
                                                                        {m_dataSourceModeChangeAction, "/user/hand/right/input/a/click"},
                                                                  });
            }

            m_jointMaterial = Pbr::Material::CreateFlat(m_context.PbrResources, Pbr::RGBA::White, 0.85f, 0.01f);

            auto createJointObjects = [&](HandData& handData) {
                auto jointModel = std::make_shared<Pbr::Model>();
                Pbr::PrimitiveBuilder primitiveBuilder;

                // Create a axis object attached to each joint location
                for (uint32_t k = 0; k < std::size(handData.PbrNodeIndices); k++) {
                    handData.PbrNodeIndices[k] = jointModel->AddNode(DirectX::XMMatrixIdentity(), Pbr::RootNodeIndex, "joint");
                    primitiveBuilder.AddAxis(1.0f, 0.5f, handData.PbrNodeIndices[k]);
                }

                // Now that the axis have been added for each joint into the primitive builder,
                // it can be baked into the model as a single primitive.
                jointModel->AddPrimitive(Pbr::Primitive(m_context.PbrResources, primitiveBuilder, m_jointMaterial));
                handData.JointModel = AddObject(std::make_shared<engine::PbrModelObject>(std::move(jointModel)));
                handData.JointModel->SetVisible(false);
            };

            createJointObjects(m_leftHandData);
            createJointObjects(m_rightHandData);
            CreateHandTrackers();

            m_statusText = std::make_unique<engine::TextTexture>(m_context, GetTextInfo());
            const auto material = m_statusText->CreatePbrMaterial(m_context.PbrResources);
            // Low and close so it stays readable without covering the hands or other scenes.
            m_statusObject = AddObject(engine::CreateQuad(m_context.PbrResources, {0.3f, 0.15f}, material));
            m_statusObject->Pose() = Pose::Translation({0, -0.4f, -0.7f});

            // Set a clap detector that will toggle the display mode.
            m_clapDetector = std::make_unique<StateChangeDetector>(
                [this](XrTime time) {
                    const XrHandJointLocationEXT& leftPalmLocation = m_leftHandData.JointLocations[XR_HAND_JOINT_PALM_EXT];
                    const XrHandJointLocationEXT& rightPalmLocation = m_rightHandData.JointLocations[XR_HAND_JOINT_PALM_EXT];

                    if (xr::math::Pose::IsPoseValid(leftPalmLocation) && xr::math::Pose::IsPoseValid(rightPalmLocation)) {
                        const XMVECTOR leftPalmPosition = xr::math::LoadXrVector3(leftPalmLocation.pose.position);
                        const XMVECTOR rightPalmPosition = xr::math::LoadXrVector3(rightPalmLocation.pose.position);
                        const float distance = XMVectorGetX(XMVector3Length(XMVectorSubtract(leftPalmPosition, rightPalmPosition)));
                        return distance - leftPalmLocation.radius - rightPalmLocation.radius < 0.02f /*meter*/;
                    }

                    return false;
                },
                [this]() {
                });
        }

        void OnUpdate(const engine::FrameTime& frameTime) override {
            XrActionStateBoolean state{XR_TYPE_ACTION_STATE_BOOLEAN};
            XrActionStateGetInfo getInfo{XR_TYPE_ACTION_STATE_GET_INFO};
            getInfo.action = m_motionRangeModeChangeAction;
            CHECK_XRCMD(xrGetActionStateBoolean(m_context.Session.Handle, &getInfo, &state));
            const bool isMotionRangeModeChangeButtonPressed = state.isActive && state.changedSinceLastSync && state.currentState;
            if (isMotionRangeModeChangeButtonPressed) {
                m_motionRangeMode = (MotionRangeMode)(((uint32_t)m_motionRangeMode + 1) % (uint32_t)MotionRangeMode::Count);
            }

            getInfo.action = m_dataSourceModeChangeAction;
            CHECK_XRCMD(xrGetActionStateBoolean(m_context.Session.Handle, &getInfo, &state));
            const bool isDataSourceModeChangeButtonPressed = state.isActive && state.changedSinceLastSync && state.currentState;
            if (isDataSourceModeChangeButtonPressed && m_context.Extensions.SupportsHandTrackingDataSource) {
                m_dataSourceMode = (DataSourceMode)(((uint32_t)m_dataSourceMode + 1) % (uint32_t)DataSourceMode::Count);
                CreateHandTrackers();
            }

            fmt::memory_buffer status;
            fmt::format_to(fmt::appender(status), "Motion range (X): {}\n", ToString(m_motionRangeMode));
            if (m_context.Extensions.SupportsHandTrackingDataSource) {
                fmt::format_to(fmt::appender(status), "Data source (A): {}\n", ToString(m_dataSourceMode));
            } else {
                fmt::format_to(fmt::appender(status), "Data source: extension not enabled\n");
            }

            for (HandData& handData : {std::ref(m_leftHandData), std::ref(m_rightHandData)}) {
                XrHandJointsMotionRangeInfoEXT motionRangeInfo{XR_TYPE_HAND_JOINTS_MOTION_RANGE_INFO_EXT};
                motionRangeInfo.handJointsMotionRange = m_motionRangeMode == MotionRangeMode::Unobstructed
                                                            ? XR_HAND_JOINTS_MOTION_RANGE_UNOBSTRUCTED_EXT
                                                            : XR_HAND_JOINTS_MOTION_RANGE_CONFORMING_TO_CONTROLLER_EXT;
                XrHandJointsLocateInfoEXT locateInfo{XR_TYPE_HAND_JOINTS_LOCATE_INFO_EXT, &motionRangeInfo};
                locateInfo.baseSpace = m_context.AppSpace;
                locateInfo.time = frameTime.PredictedDisplayTime;

                XrHandJointLocationsEXT locations{XR_TYPE_HAND_JOINT_LOCATIONS_EXT};
                locations.jointCount = (uint32_t)handData.JointLocations.size();
                locations.jointLocations = handData.JointLocations.data();
                XrHandTrackingDataSourceStateEXT dataSourceState{XR_TYPE_HAND_TRACKING_DATA_SOURCE_STATE_EXT};
                if (m_context.Extensions.SupportsHandTrackingDataSource) {
                    xr::InsertExtensionStruct(locations, dataSourceState);
                }
                CHECK_XRCMD(xrLocateHandJointsEXT(handData.TrackerHandle.Get(), &locateInfo, &locations));

                const char* handName = &handData == &m_leftHandData ? "Left" : "Right";
                if (m_context.Extensions.SupportsHandTrackingDataSource) {
                    fmt::format_to(fmt::appender(status),
                                   "{}: active={} source={}\n",
                                   handName,
                                   dataSourceState.isActive ? 1 : 0,
                                   dataSourceState.isActive ? ToString(dataSourceState.dataSource) : "-");
                } else {
                    fmt::format_to(fmt::appender(status), "{}: isActive={}\n", handName, locations.isActive ? 1 : 0);
                }

                bool jointsVisible = m_mode == HandDisplayMode::Joints;

                if (jointsVisible) {
                    jointsVisible = UpdateJoints(handData, m_context.AppSpace, frameTime.PredictedDisplayTime);
                }

                handData.JointModel->SetVisible(jointsVisible);
            }

            // Detect hand clap to toggle hand display mode.
            m_clapDetector->Update(frameTime.PredictedDisplayTime);

            const std::string statusText = fmt::to_string(status);
            if (statusText != m_statusString) {
                m_statusString = statusText;
                m_statusText->Draw(m_statusString.c_str());
                m_statusObject->GetModel()->GetPrimitive(0).SetMaterial(m_statusText->CreatePbrMaterial(m_context.PbrResources));
            }
        }

        // The data source is fixed at tracker creation, so changing it requires recreating the trackers.
        void CreateHandTrackers() {
            std::vector<XrHandTrackingDataSourceEXT> dataSources;
            if (m_dataSourceMode != DataSourceMode::Controller) {
                dataSources.push_back(XR_HAND_TRACKING_DATA_SOURCE_UNOBSTRUCTED_EXT);
            }
            if (m_dataSourceMode != DataSourceMode::Unobstructed) {
                dataSources.push_back(XR_HAND_TRACKING_DATA_SOURCE_CONTROLLER_EXT);
            }
            XrHandTrackingDataSourceInfoEXT dataSourceInfo{XR_TYPE_HAND_TRACKING_DATA_SOURCE_INFO_EXT};
            dataSourceInfo.requestedDataSourceCount = (uint32_t)dataSources.size();
            dataSourceInfo.requestedDataSources = dataSources.data();

            for (const auto& [hand, handData] : {std::tuple<XrHandEXT, HandData&>{XR_HAND_LEFT_EXT, m_leftHandData},
                                                 std::tuple<XrHandEXT, HandData&>{XR_HAND_RIGHT_EXT, m_rightHandData}}) {
                XrHandTrackerCreateInfoEXT createInfo{XR_TYPE_HAND_TRACKER_CREATE_INFO_EXT};
                createInfo.hand = hand;
                createInfo.handJointSet = XR_HAND_JOINT_SET_DEFAULT_EXT;
                if (m_context.Extensions.SupportsHandTrackingDataSource) {
                    xr::InsertExtensionStruct(createInfo, dataSourceInfo);
                }
                CHECK_XRCMD(
                    xrCreateHandTrackerEXT(m_context.Session.Handle, &createInfo, handData.TrackerHandle.Put(xrDestroyHandTrackerEXT)));
            }
        }

        static engine::TextTextureInfo GetTextInfo() {
            engine::TextTextureInfo textInfo(256, 128); // pixels
            textInfo.Margin = 5;                        // pixels
            textInfo.FontSize = 14.0f;                  // DPI
            textInfo.Foreground = Pbr::RGBA::White;
            textInfo.Background = Pbr::FromSRGB(DirectX::Colors::DarkSlateBlue);
            textInfo.TextAlignment = DWRITE_TEXT_ALIGNMENT_LEADING;
            textInfo.ParagraphAlignment = DWRITE_PARAGRAPH_ALIGNMENT_NEAR;
            return textInfo;
        }

        struct HandData {
            xr::HandTrackerHandle TrackerHandle;

            // Data to display hand joints tracking
            std::shared_ptr<engine::PbrModelObject> JointModel;
            std::array<Pbr::NodeIndex_t, XR_HAND_JOINT_COUNT_EXT> PbrNodeIndices{};
            std::array<XrHandJointLocationEXT, XR_HAND_JOINT_COUNT_EXT> JointLocations{};

            HandData() = default;
            HandData(HandData&&) = delete;
            HandData(const HandData&) = delete;
        };

        bool UpdateJoints(HandData& handData, XrSpace referenceSpace, XrTime time) {
            bool jointsVisible = false;

            for (uint32_t k = 0; k < XR_HAND_JOINT_COUNT_EXT; k++) {
                if (xr::math::Pose::IsPoseValid(handData.JointLocations[k])) {
                    Pbr::Node& jointNode = handData.JointModel->GetModel()->GetNode(handData.PbrNodeIndices[k]);

                    const float radius = handData.JointLocations[k].radius;
                    jointNode.SetTransform(XMMatrixScaling(radius, radius, radius) * xr::math::LoadXrPose(handData.JointLocations[k].pose));

                    jointsVisible = true;
                }
            }

            return jointsVisible;
        }

        // Detects two spaces collide to each other
        class StateChangeDetector {
        public:
            StateChangeDetector(std::function<bool(XrTime)> getState, std::function<void()> callback)
                : m_getState(std::move(getState))
                , m_callback(std::move(callback)) {
            }

            void Update(XrTime time) {
                bool state = m_getState(time);
                if (m_lastState != state) {
                    m_lastState = state;
                    if (state) { // trigger on rising edge
                        m_callback();
                    }
                }
            }

        private:
            const std::function<bool(XrTime)> m_getState;
            const std::function<void()> m_callback;
            std::optional<bool> m_lastState{};
        };

        enum class HandDisplayMode { Joints, Count };
        HandDisplayMode m_mode{HandDisplayMode::Joints};

        enum class MotionRangeMode { Unobstructed, Controller, Count };
        MotionRangeMode m_motionRangeMode{MotionRangeMode::Unobstructed};
        XrAction m_motionRangeModeChangeAction{XR_NULL_HANDLE};

        enum class DataSourceMode { Both, Unobstructed, Controller, Count };
        DataSourceMode m_dataSourceMode{DataSourceMode::Both};
        XrAction m_dataSourceModeChangeAction{XR_NULL_HANDLE};

        static const char* ToString(MotionRangeMode mode) {
            return mode == MotionRangeMode::Unobstructed ? "unobstructed" : "conforming to controller";
        }

        static const char* ToString(DataSourceMode mode) {
            switch (mode) {
            case DataSourceMode::Both:
                return "unobstructed + controller";
            case DataSourceMode::Unobstructed:
                return "unobstructed";
            default:
                return "controller";
            }
        }

        static const char* ToString(XrHandTrackingDataSourceEXT dataSource) {
            switch (dataSource) {
            case XR_HAND_TRACKING_DATA_SOURCE_UNOBSTRUCTED_EXT:
                return "unobstructed";
            case XR_HAND_TRACKING_DATA_SOURCE_CONTROLLER_EXT:
                return "controller";
            case XR_HAND_TRACKING_DATA_SOURCE_UNOBSTRUCTED_WIDE_MOTION_META:
                return "unobstructed wide motion";
            default:
                return "unknown";
            }
        }

        std::unique_ptr<engine::TextTexture> m_statusText;
        std::shared_ptr<engine::PbrModelObject> m_statusObject;
        std::string m_statusString;

        std::shared_ptr<Pbr::Material> m_jointMaterial;

        HandData m_leftHandData;
        HandData m_rightHandData;
        std::unique_ptr<StateChangeDetector> m_clapDetector;
    };
} // namespace

std::unique_ptr<engine::Scene> TryCreateHandTrackingScene(engine::Context& context) {
    if (!context.Extensions.SupportsHandJointTracking || !context.System.HandTrackingProperties.supportsHandTracking) {
        return nullptr;
    }

    return std::make_unique<HandTrackingScene>(context);
}
