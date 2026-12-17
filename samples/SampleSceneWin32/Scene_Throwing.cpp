#include "pch.h"
#include <XrUtility/XrHandle.h>
#include <XrUtility/XrString.h>
#include <XrSceneLib/PbrModelObject.h>
#include <XrSceneLib/Scene.h>

using namespace DirectX;

namespace {
    struct ThrowingScene : public engine::Scene {
        explicit ThrowingScene(engine::Context& context)
            : Scene(context) {
            sample::ActionSet& actionSet = ActionContext().CreateActionSet("throwing_scene_actions", "Throwing Scene Actions");

            const std::vector<std::string> subactionPathBothHands = {"/user/hand/right", "/user/hand/left"};

            m_throwingActionPose =
                actionSet.CreateAction("throwing_pose", "Throwing Pose", XR_ACTION_TYPE_POSE_INPUT, subactionPathBothHands);

            m_throwingAction =
                actionSet.CreateAction("throwing_action", "Throw Action", XR_ACTION_TYPE_BOOLEAN_INPUT, subactionPathBothHands);


            ActionContext().SuggestInteractionProfileBindings("/interaction_profiles/khr/simple_controller",
                                                              {
                                                                  {m_throwingActionPose, "/user/hand/right/input/grip/pose"},
                                                                  {m_throwingActionPose, "/user/hand/left/input/grip/pose"},
                                                                  {m_throwingAction, "/user/hand/right/input/select/click"},
                                                                  {m_throwingAction, "/user/hand/left/input/select/click"},
                                                              });

            ActionContext().SuggestInteractionProfileBindings("/interaction_profiles/oculus/touch_controller",
                                                              {
                                                                  {m_throwingActionPose, "/user/hand/right/input/aim/pose"},
                                                                  {m_throwingActionPose, "/user/hand/left/input/aim/pose"},
                                                                  {m_throwingAction, "/user/hand/right/input/squeeze/value"},
                                                                  {m_throwingAction, "/user/hand/left/input/squeeze/value"},
                                                              });

            ActionContext().SuggestInteractionProfileBindings("/interaction_profiles/microsoft/motion_controller",
                                                              {
                                                                  {m_throwingActionPose, "/user/hand/right/input/aim/pose"},
                                                                  {m_throwingActionPose, "/user/hand/left/input/aim/pose"},
                                                                  {m_throwingAction, "/user/hand/right/input/squeeze/click"},
                                                                  {m_throwingAction, "/user/hand/left/input/squeeze/click"},
                                                              });

            if (context.Extensions.SupportsHPMixedRealityController) {
                ActionContext().SuggestInteractionProfileBindings("/interaction_profiles/hp/mixed_reality_controller",
                                                                  {
                                                                      {m_throwingActionPose, "/user/hand/right/input/aim/pose"},
                                                                      {m_throwingActionPose, "/user/hand/left/input/aim/pose"},
                                                                      {m_throwingAction, "/user/hand/right/input/squeeze/value"},
                                                                      {m_throwingAction, "/user/hand/left/input/squeeze/value"},
                                                                  });
            }

            if (context.Extensions.SupportsValveFrameController) {
                ActionContext().SuggestInteractionProfileBindings("/interaction_profiles/valve/frame_controller_valve",
                                                                  {
                                                                      {m_throwingActionPose, "/user/hand/left/input/aim/pose"},
                                                                      {m_throwingActionPose, "/user/hand/right/input/aim/pose"},
                                                                      {m_throwingAction, "/user/hand/right/input/squeeze/value"},
                                                                      {m_throwingAction, "/user/hand/left/input/squeeze/value"},
                                                                  });
            }

            XrReferenceSpaceCreateInfo spaceCreateInfo{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
            if (m_context.Session.SupportsStageSpace) {
                spaceCreateInfo.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_STAGE;
                spaceCreateInfo.poseInReferenceSpace = xr::math::Pose::Identity();
            } else {
                spaceCreateInfo.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
                spaceCreateInfo.poseInReferenceSpace = xr::math::Pose::Translation({0, -1.5f, 0});
            }
            CHECK_XRCMD(xrCreateReferenceSpace(m_context.Session.Handle, &spaceCreateInfo, m_floorSpace.Put(xrDestroySpace)));
        }

        ~ThrowingScene() {
            m_leftThrowingSpaces.clear();
            m_rightThrowingSpaces.clear();
        }

        void OnEvent(const XrEventDataBuffer& eventData) override {
            if (auto* interactionProfileChangedEvent = xr::event_cast<XrEventDataInteractionProfileChanged>(&eventData)) {
                m_leftThrowingSpaces.clear();
                m_rightThrowingSpaces.clear();
                RecreateSpaces();
            }
        }

        void RecreateSpaces() {
            // Constructs and initializes a ThrowingSpace, creating a new action space
            auto createThrowingSpace = [&](XrPath subactionPath, float offsetDistance) -> ThrowingSpace {
                ThrowingSpace throwingSpace;
                XrActionSpaceCreateInfo throwSpaceCreateInfo{XR_TYPE_ACTION_SPACE_CREATE_INFO};
                throwSpaceCreateInfo.action = m_throwingActionPose;
                throwSpaceCreateInfo.subactionPath = subactionPath;

                throwSpaceCreateInfo.poseInActionSpace = xr::math::Pose::Translation({0, 0, -offsetDistance});

                CHECK_XRCMD(xrCreateActionSpace(m_context.Session.Handle, &throwSpaceCreateInfo, throwingSpace.space.Put(xrDestroySpace)));
                return throwingSpace;
            };

            std::vector<float> offsets = {0.0f, 0.33f, 0.66f, 1.0f};
            std::transform(
                offsets.cbegin(), offsets.cend(), std::back_inserter(m_leftThrowingSpaces), [&](const float offset) -> auto {
                    return createThrowingSpace(m_context.Instance.LeftHandPath, offset);
                });
            std::transform(
                offsets.cbegin(), offsets.cend(), std::back_inserter(m_rightThrowingSpaces), [&](const float offset) -> auto {
                    return createThrowingSpace(m_context.Instance.RightHandPath, offset);
                });
        }

        void OnUpdate(const engine::FrameTime& frameTime) override {
            // Create spaces on first update using default interaction profiles
            if (frameTime.FrameIndex == 0) {
                RecreateSpaces();
            }

            auto updateThrowingSpaces = [&](auto& throwingSpaces, auto subactionPath) {
                XrActionStateBoolean throwingActionState{XR_TYPE_ACTION_STATE_BOOLEAN};
                XrActionStateGetInfo actionGetInfo{XR_TYPE_ACTION_STATE_GET_INFO};
                actionGetInfo.action = m_throwingAction;
                actionGetInfo.subactionPath = subactionPath;
                CHECK_XRCMD(xrGetActionStateBoolean(m_context.Session.Handle, &actionGetInfo, &throwingActionState));

                auto GetCubeColor = [i = 0,
                                     colors = std::vector<DirectX::XMVECTORF32>{DirectX::Colors::Blue,
                                                                                DirectX::Colors::DeepSkyBlue,
                                                                                DirectX::Colors::Cyan,
                                                                                DirectX::Colors::LightBlue}]() mutable {
                    return Pbr::FromSRGB(colors[(i++) % colors.size()]);
                };

                // Creating or throw cubes
                if (throwingActionState.isActive && throwingActionState.changedSinceLastSync) {
                    for (ThrowingSpace& throwingSpace : throwingSpaces) {
                        if (throwingActionState.currentState && !throwingSpace.object) {
                            throwingSpace.object =
                                AddObject(engine::CreateCube(m_context.PbrResources, {0.05f, 0.05f, 0.05f}, GetCubeColor()));
                        } else if (throwingSpace.object) {
                            // We must relate the space here using the action's last changed time and not the predicted display time in
                            // order for throwing to be correct. If we were to use the predicted display time, the angular change of the
                            // controller will cause the object to be thrown in an unintended direction.
                            XrSpaceVelocity velocity{XR_TYPE_SPACE_VELOCITY};
                            XrSpaceLocation location{XR_TYPE_SPACE_LOCATION, &velocity};
                            CHECK_XRCMD(xrLocateSpace(
                                throwingSpace.space.Get(), m_context.AppSpace, throwingActionState.lastChangeTime, &location));

                            if (xr::math::Pose::IsPoseValid(location)) {
                                throwingSpace.object->Pose() = location.pose;
                                throwingSpace.object->Motion.SetGravity();
                                throwingSpace.object->Motion.SetVelocity(velocity);
                                throwingSpace.object->Motion.Enabled = true;
                                throwingSpace.object = nullptr; // Detach from the hand
                            }
                        }
                    }
                } else if (!throwingActionState.isActive) {
                    // If action is no longer active (like hands going out of tracking on HoloLens) then clean up any attached cubes.
                    for (ThrowingSpace& throwingSpace : throwingSpaces) {
                        if (throwingSpace.object) {
                            RemoveObject(throwingSpace.object);
                            throwingSpace.object = nullptr;
                        }
                    }
                }

                // Update each object's location to match the throwing space
                for (ThrowingSpace& throwingSpace : throwingSpaces) {
                    if (throwingSpace.object) {
                        XrSpaceVelocity motion{XR_TYPE_SPACE_VELOCITY};
                        XrSpaceLocation location{XR_TYPE_SPACE_LOCATION, &motion};
                        CHECK_XRCMD(
                            xrLocateSpace(throwingSpace.space.Get(), m_context.AppSpace, frameTime.PredictedDisplayTime, &location));
                        if (xr::math::Pose::IsPoseValid(location)) {
                            throwingSpace.object->Pose() = location.pose;
                        }
                    }
                }
            };

            updateThrowingSpaces(m_leftThrowingSpaces, m_context.Instance.LeftHandPath);
            updateThrowingSpaces(m_rightThrowingSpaces, m_context.Instance.RightHandPath);

            // If the floor is not being tracked, use y=-1.5 meters in app space temporarily.
            float floorY = -1.5f;
            XrSpaceLocation location{XR_TYPE_SPACE_LOCATION};
            CHECK_XRCMD(xrLocateSpace(m_floorSpace.Get(), m_context.AppSpace, frameTime.PredictedDisplayTime, &location));
            if (xr::math::Pose::IsPoseValid(location)) {
                floorY = location.pose.position.y;
            }

            // Stop any thrown objects when they drop below the floor.
            for (auto obj : GetObjects()) {
                if (obj->Motion.Enabled && obj->Pose().position.y < floorY) {
                    obj->Motion.Enabled = false;
                    obj->Pose().position.y = floorY;
                }
            }
        }

        XrAction m_throwingActionPose{XR_NULL_HANDLE};
        XrAction m_throwingAction{XR_NULL_HANDLE};

        struct ThrowingSpace {
            xr::SpaceHandle space;
            std::shared_ptr<engine::Object> object; // An object currently being thrown from this space
        };
        std::vector<ThrowingSpace> m_rightThrowingSpaces;
        std::vector<ThrowingSpace> m_leftThrowingSpaces;

        xr::SpaceHandle m_floorSpace;
    };
} // namespace

std::unique_ptr<engine::Scene> TryCreateThrowingScene(engine::Context& context) {
    return std::make_unique<ThrowingScene>(context);
}
