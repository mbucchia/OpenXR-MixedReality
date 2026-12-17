// Copyright (c) Microsoft Corporation.
// Licensed under the MIT License.

#include "pch.h"
#include <XrSceneLib/PbrModelObject.h>
#include <XrSceneLib/TextTexture.h>
#include <XrSceneLib/Scene.h>

using namespace DirectX;
using namespace xr::math;

namespace {

    // The inputs reported by XR_FB_hand_tracking_aim: either a status bit or a pinch strength.
    struct AimComponentInfo {
        const char* Label;
        XrHandTrackingAimFlagsFB Bit;
        float XrHandTrackingAimStateFB::*Strength;
    };

    const AimComponentInfo AimComponents[] = {
        {"computed", XR_HAND_TRACKING_AIM_COMPUTED_BIT_FB, nullptr},
        {"valid", XR_HAND_TRACKING_AIM_VALID_BIT_FB, nullptr},
        {"index pinching", XR_HAND_TRACKING_AIM_INDEX_PINCHING_BIT_FB, nullptr},
        {"middle pinching", XR_HAND_TRACKING_AIM_MIDDLE_PINCHING_BIT_FB, nullptr},
        {"ring pinching", XR_HAND_TRACKING_AIM_RING_PINCHING_BIT_FB, nullptr},
        {"little pinching", XR_HAND_TRACKING_AIM_LITTLE_PINCHING_BIT_FB, nullptr},
        {"system gesture", XR_HAND_TRACKING_AIM_SYSTEM_GESTURE_BIT_FB, nullptr},
        {"dominant hand", XR_HAND_TRACKING_AIM_DOMINANT_HAND_BIT_FB, nullptr},
        {"menu pressed", XR_HAND_TRACKING_AIM_MENU_PRESSED_BIT_FB, nullptr},
        {"index pinch strength", 0, &XrHandTrackingAimStateFB::pinchStrengthIndex},
        {"middle pinch strength", 0, &XrHandTrackingAimStateFB::pinchStrengthMiddle},
        {"ring pinch strength", 0, &XrHandTrackingAimStateFB::pinchStrengthRing},
        {"little pinch strength", 0, &XrHandTrackingAimStateFB::pinchStrengthLittle},
    };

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
            if (m_context.Extensions.SupportsHandTrackingAim) {
                CreateAimObjects(m_leftHandData, true);
                CreateAimObjects(m_rightHandData, false);
            }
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
                XrHandTrackingAimStateFB aimState{XR_TYPE_HAND_TRACKING_AIM_STATE_FB};
                if (m_context.Extensions.SupportsHandTrackingAim) {
                    xr::InsertExtensionStruct(locations, aimState);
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
                if (m_context.Extensions.SupportsHandTrackingAim) {
                    UpdateAim(handData, locations.isActive, aimState);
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

            // Data to display XR_FB_hand_tracking_aim inputs
            std::shared_ptr<engine::Object> AimRoot;
            std::shared_ptr<engine::Object> AimPanelRoot;
            std::vector<std::shared_ptr<engine::PbrModelObject>> AimValueObjects; // One per entry in AimComponents.

            HandData() = default;
            HandData(HandData&&) = delete;
            HandData(const HandData&) = delete;
        };

        // Creates the aim ray, and the panel on the back of the hand listing the aim inputs with a value bar for each, like the
        // controller actions scene.
        void CreateAimObjects(HandData& handData, bool isLeft) {
            handData.AimRoot = AddObject(engine::CreateObject());
            handData.AimRoot->SetVisible(false);

            auto aimRay = AddObject(engine::CreateCube(m_context.PbrResources, {0.001f, 0.001f, 2.f}, Pbr::RGBA::White));
            aimRay->Pose() = Pose::Translation({0, 0, -1.f});
            aimRay->SetParent(handData.AimRoot);

            auto axis = AddObject(engine::CreateAxis(m_context.PbrResources, 0.05f, 0.001f));
            axis->SetParent(handData.AimRoot);

            // The panel follows the palm joint, whose +Y points out of the back of the hand.
            handData.AimPanelRoot = AddObject(engine::CreateObject());
            handData.AimPanelRoot->SetVisible(false);

            fmt::memory_buffer buffer;
            fmt::format_to(fmt::appender(buffer), "{} hand\nXR_FB_hand_tracking_aim\n\n", isLeft ? "Left" : "Right");
            std::vector<size_t> labelOffsets;
            for (const AimComponentInfo& component : AimComponents) {
                labelOffsets.push_back(buffer.size());
                fmt::format_to(fmt::appender(buffer), "{}\n", component.Label);
            }

            std::vector<float> labelPositions;
            auto textObject = AddObject(CreateTextObject(m_context, isLeft, fmt::to_string(buffer), labelOffsets, labelPositions));
            textObject->SetParent(handData.AimPanelRoot);
            const float offset = isLeft ? -0.1f : 0.1f;
            constexpr float textScale = 0.1f;
            // Lay the panel flat beside the hand, facing -Y, its top toward the fingertips, to the outer side of the hand.
            textObject->Pose() = {{0, -0.707f, 0.707f, 0}, {offset, 0.02f, 0}};
            textObject->Scale() = {textScale, textScale, textScale};

            // Place each value bar at the outer edge of the text, level with its label.
            const XrPosef& textPose = textObject->Pose();
            handData.AimValueObjects.clear();
            for (size_t i = 0; i < std::size(AimComponents); i++) {
                const float labelPosition = i < labelPositions.size() ? labelPositions[i] : 0.f;
                XrVector3f position;
                xr::math::StoreXrVector3(&position,
                                         XMVector3Rotate(XMVectorSet(0, labelPosition * textScale, 0, 0),
                                                         xr::math::LoadXrQuaternion(textPose.orientation)));
                auto placement = AddObject(engine::CreateObject());
                placement->SetParent(handData.AimPanelRoot);
                placement->Pose() = Pose::Translation({offset * 1.5f, textPose.position.y, textPose.position.z + position.z});

                auto value = AddObject(engine::CreateCube(m_context.PbrResources, {1, 1, 1}, Pbr::RGBA::White));
                value->SetParent(placement);
                handData.AimValueObjects.push_back(std::move(value));
            }
        }

        void UpdateAim(HandData& handData, bool isActive, const XrHandTrackingAimStateFB& aimState) {
            const XrHandJointLocationEXT& palm = handData.JointLocations[XR_HAND_JOINT_PALM_EXT];
            const bool panelVisible = isActive && xr::math::Pose::IsPoseValid(palm);
            handData.AimPanelRoot->SetVisible(panelVisible);
            if (panelVisible) {
                handData.AimPanelRoot->Pose() = palm.pose;
            }

            const bool aimVisible = isActive && (aimState.status & XR_HAND_TRACKING_AIM_VALID_BIT_FB);
            handData.AimRoot->SetVisible(aimVisible);
            if (aimVisible) {
                handData.AimRoot->Pose() = aimState.aimPose;
            }

            for (size_t i = 0; i < std::size(AimComponents) && i < handData.AimValueObjects.size(); i++) {
                const AimComponentInfo& component = AimComponents[i];
                const float value =
                    component.Strength ? aimState.*component.Strength : ((aimState.status & component.Bit) ? 1.f : 0.f);

                // Same slide bar as the controller actions scene: solid when the hand is active, wireframe otherwise.
                const float u = 0.0021f;
                const float s = (1 + 10.f * value) * u;
                const float p = (1 + 5.0f * value) * u;
                auto& valueObject = handData.AimValueObjects[i];
                valueObject->Pose() = Pose::Translation({p, 0, 0});
                valueObject->Scale() = {s, u, u};
                valueObject->SetFillMode(isActive ? Pbr::FillMode::Solid : Pbr::FillMode::Wireframe);
            }
        }

        // Creates the quad (1 unit wide) showing the text, sized to fit the whole text. For each of labelOffsets (UTF-8 byte
        // offsets in text), returns in labelPositions the vertical position in the quad of the center of the line containing
        // it.
        static std::shared_ptr<engine::PbrModelObject> CreateTextObject(engine::Context& context,
                                                                        bool isLeft,
                                                                        const std::string& text,
                                                                        const std::vector<size_t>& labelOffsets,
                                                                        std::vector<float>& labelPositions) {
            constexpr uint32_t width = 480, maxHeight = 16384; // pixels
            engine::TextTextureInfo textInfo{width, maxHeight};
            textInfo.FontSize = 18;
            textInfo.Foreground = Pbr::RGBA::White;
            textInfo.Background = Pbr::FromSRGB(Colors::DarkSlateGray);
            textInfo.Margin = 5; // pixels
            textInfo.TextAlignment = isLeft ? DWRITE_TEXT_ALIGNMENT_LEADING : DWRITE_TEXT_ALIGNMENT_TRAILING;
            // Near alignment keeps the line positions independent of the texture height.
            textInfo.ParagraphAlignment = DWRITE_PARAGRAPH_ALIGNMENT_NEAR;

            const engine::TextLayoutMetrics metrics = engine::MeasureText(textInfo, text.c_str(), labelOffsets);
            textInfo.Height = std::clamp((uint32_t)std::ceil(metrics.Height), 1u, maxHeight);

            engine::TextTexture textTexture(context, textInfo);
            textTexture.Draw(text.c_str());
            const auto material = textTexture.CreatePbrMaterial(context.PbrResources);
            // Disable alpha blending because this text box set a background color
            material->SetAlphaBlended(false);
            // The panel follows the hand, so make sure it is visible from either side.
            material->SetDoubleSided(true);

            // The quad always has a width of 1 meter, and the top of the texture is at +Y.
            const float quadHeight = float(textInfo.Height) / float(width);
            labelPositions.clear();
            for (const float lineCenter : metrics.LineCenters) {
                labelPositions.push_back(quadHeight / 2 - lineCenter / float(width));
            }
            return engine::CreateQuad(context.PbrResources, {1, quadHeight}, material);
        }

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
