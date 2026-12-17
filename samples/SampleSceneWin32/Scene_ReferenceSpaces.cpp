#include "pch.h"
#include <XrSceneLib/PbrModelObject.h>
#include <XrSceneLib/SpaceObject.h>
#include <XrSceneLib/Scene.h>

using namespace xr::math;

namespace {

    //
    // This sample places an axis marker at the origin of each reference space supported by the runtime.
    // Each space uses a different axis length so overlapping origins can still be told apart:
    // LOCAL = 0.1m, STATIONARY = 0.2m, LOCAL_FLOOR = 0.3m, STAGE = 0.4m.
    //
    struct ReferenceSpacesScene : public engine::Scene {
        explicit ReferenceSpacesScene(engine::Context& context)
            : Scene(context) {
            AddAxis(XR_REFERENCE_SPACE_TYPE_LOCAL, 0.1f, 0.05f);
            AddAxis(XR_REFERENCE_SPACE_TYPE_STATIONARY_EXT, 0.2f, 0.03f);
            // The runtime lists LOCAL_FLOOR either through XR_EXT_local_floor or as core OpenXR 1.1.
            AddAxis(XR_REFERENCE_SPACE_TYPE_LOCAL_FLOOR, 0.3f, 0.02f);
            AddAxis(XR_REFERENCE_SPACE_TYPE_STAGE, 0.4f, 0.01f);
        }

    private:
        void AddAxis(XrReferenceSpaceType type, float length, float thickness) {
            if (!xr::Contains(m_context.Session.SupportedReferenceSpaces, type)) {
                return;
            }

            XrReferenceSpaceCreateInfo createInfo{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
            createInfo.referenceSpaceType = type;
            createInfo.poseInReferenceSpace = Pose::Identity();
            xr::SpaceHandle space;
            CHECK_XRCMD(xrCreateReferenceSpace(m_context.Session.Handle, &createInfo, space.Put(xrDestroySpace)));

            auto root = AddObject(engine::CreateSpaceObject(std::move(space)));
            auto axis = AddObject(engine::CreateAxis(m_context.PbrResources, length, thickness));
            axis->SetParent(root);
        }
    };
} // namespace

std::unique_ptr<engine::Scene> TryCreateReferenceSpacesScene(engine::Context& context) {
    return std::make_unique<ReferenceSpacesScene>(context);
}
