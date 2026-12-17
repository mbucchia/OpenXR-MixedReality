// Copyright (c) Microsoft Corporation.
// Licensed under the MIT License.

#include "pch.h"
#include <pbr/GltfLoader.h>
#include <SampleShared/Trace.h>
#include <XrSceneLib/PbrModelObject.h>
#include <XrSceneLib/Scene.h>

using namespace DirectX;

namespace {

    //
    // This sample renders the controller models provided by the runtime through XR_EXT_interaction_render_model,
    // loading each glTF asset and animating its parts with XR_EXT_render_model.
    //
    struct ControllerModelScene : public engine::Scene {
        explicit ControllerModelScene(engine::Context& context)
            : Scene(context) {
        }

        void OnEvent(const XrEventDataBuffer& eventData) override {
            if (xr::event_cast<XrEventDataInteractionRenderModelsChangedEXT>(&eventData)) {
                m_modelsDirty = true;
            }
        }

        void OnUpdate(const engine::FrameTime& frameTime) override {
            if (m_modelsDirty) {
                m_modelsDirty = false;
                ReloadModels();
            }

            for (RenderModel& model : m_models) {
                XrSpaceLocation location{XR_TYPE_SPACE_LOCATION};
                CHECK_XRCMD(xrLocateSpace(model.Space.Get(), m_context.AppSpace, frameTime.PredictedDisplayTime, &location));
                const bool poseValid = xr::math::Pose::IsPoseValid(location);
                model.Object->SetVisible(poseValid);
                if (!poseValid || model.NodeStates.empty()) {
                    continue;
                }
                model.Object->Pose() = location.pose;

                XrRenderModelStateGetInfoEXT getInfo{XR_TYPE_RENDER_MODEL_STATE_GET_INFO_EXT};
                getInfo.displayTime = frameTime.PredictedDisplayTime;
                XrRenderModelStateEXT state{XR_TYPE_RENDER_MODEL_STATE_EXT};
                state.nodeStateCount = (uint32_t)model.NodeStates.size();
                state.nodeStates = model.NodeStates.data();
                CHECK_XRCMD(xrGetRenderModelStateEXT(model.Handle.Get(), &getInfo, &state));

                for (size_t i = 0; i < model.NodeStates.size(); i++) {
                    if (model.NodeIndices[i] == Pbr::NodeIndex_npos) {
                        continue;
                    }
                    const XrRenderModelNodeStateEXT& nodeState = model.NodeStates[i];
                    // Pbr nodes have no visibility flag, so hidden parts are collapsed to zero scale.
                    const XMMATRIX transform = nodeState.isVisible ? xr::math::LoadXrPose(nodeState.nodePose) : XMMatrixScaling(0, 0, 0);
                    model.Object->GetModel()->GetNode(model.NodeIndices[i]).SetTransform(transform);
                }
            }
        }

    private:
        struct RenderModel {
            // Declared before Space so the space is destroyed first, since it was created from this render model.
            xr::RenderModelHandle Handle;
            xr::SpaceHandle Space;
            std::shared_ptr<engine::PbrModelObject> Object;

            // Both are indexed by animatable node, in the order reported by the runtime.
            std::vector<Pbr::NodeIndex_t> NodeIndices;
            std::vector<XrRenderModelNodeStateEXT> NodeStates;
        };

        // Models change rarely (e.g. a controller is turned on or swapped), so everything is simply reloaded.
        void ReloadModels() {
            for (RenderModel& model : m_models) {
                RemoveObject(model.Object);
            }
            m_models.clear();

            XrInteractionRenderModelIdsEnumerateInfoEXT enumerateInfo{XR_TYPE_INTERACTION_RENDER_MODEL_IDS_ENUMERATE_INFO_EXT};
            uint32_t count = 0;
            CHECK_XRCMD(xrEnumerateInteractionRenderModelIdsEXT(m_context.Session.Handle, &enumerateInfo, 0, &count, nullptr));
            std::vector<XrRenderModelIdEXT> ids(count);
            CHECK_XRCMD(xrEnumerateInteractionRenderModelIdsEXT(m_context.Session.Handle, &enumerateInfo, count, &count, ids.data()));
            ids.resize(count);

            for (XrRenderModelIdEXT id : ids) {
                m_models.push_back(LoadModel(id));
            }
        }

        RenderModel LoadModel(XrRenderModelIdEXT id) {
            const XrSession session = m_context.Session.Handle;
            RenderModel model;

            // The glTF loader supports no glTF extensions, so the runtime must provide a model that requires none.
            XrRenderModelCreateInfoEXT createInfo{XR_TYPE_RENDER_MODEL_CREATE_INFO_EXT};
            createInfo.renderModelId = id;
            CHECK_XRCMD(xrCreateRenderModelEXT(session, &createInfo, model.Handle.Put(xrDestroyRenderModelEXT)));

            XrRenderModelPropertiesGetInfoEXT propertiesGetInfo{XR_TYPE_RENDER_MODEL_PROPERTIES_GET_INFO_EXT};
            XrRenderModelPropertiesEXT properties{XR_TYPE_RENDER_MODEL_PROPERTIES_EXT};
            CHECK_XRCMD(xrGetRenderModelPropertiesEXT(model.Handle.Get(), &propertiesGetInfo, &properties));

            XrRenderModelSpaceCreateInfoEXT spaceCreateInfo{XR_TYPE_RENDER_MODEL_SPACE_CREATE_INFO_EXT};
            spaceCreateInfo.renderModel = model.Handle.Get();
            CHECK_XRCMD(xrCreateRenderModelSpaceEXT(session, &spaceCreateInfo, model.Space.Put(xrDestroySpace)));

            // The asset is only needed while its glTF data and node names are read.
            xr::RenderModelAssetHandle asset;
            XrRenderModelAssetCreateInfoEXT assetCreateInfo{XR_TYPE_RENDER_MODEL_ASSET_CREATE_INFO_EXT};
            assetCreateInfo.cacheId = properties.cacheId;
            CHECK_XRCMD(xrCreateRenderModelAssetEXT(session, &assetCreateInfo, asset.Put(xrDestroyRenderModelAssetEXT)));

            XrRenderModelAssetDataGetInfoEXT dataGetInfo{XR_TYPE_RENDER_MODEL_ASSET_DATA_GET_INFO_EXT};
            XrRenderModelAssetDataEXT data{XR_TYPE_RENDER_MODEL_ASSET_DATA_EXT};
            CHECK_XRCMD(xrGetRenderModelAssetDataEXT(asset.Get(), &dataGetInfo, &data));
            std::vector<uint8_t> buffer(data.bufferCountOutput);
            data.bufferCapacityInput = (uint32_t)buffer.size();
            data.buffer = buffer.data();
            CHECK_XRCMD(xrGetRenderModelAssetDataEXT(asset.Get(), &dataGetInfo, &data));

            std::vector<XrRenderModelAssetNodePropertiesEXT> nodeProperties(properties.animatableNodeCount);
            XrRenderModelAssetPropertiesGetInfoEXT assetPropertiesGetInfo{XR_TYPE_RENDER_MODEL_ASSET_PROPERTIES_GET_INFO_EXT};
            XrRenderModelAssetPropertiesEXT assetProperties{XR_TYPE_RENDER_MODEL_ASSET_PROPERTIES_EXT};
            assetProperties.nodePropertyCount = (uint32_t)nodeProperties.size();
            assetProperties.nodeProperties = nodeProperties.data();
            CHECK_XRCMD(xrGetRenderModelAssetPropertiesEXT(asset.Get(), &assetPropertiesGetInfo, &assetProperties));

            std::shared_ptr<Pbr::Model> pbrModel = Gltf::FromGltfBinary(m_context.PbrResources, buffer.data(), (uint32_t)buffer.size());
            uint32_t missingNodes = 0;
            for (const XrRenderModelAssetNodePropertiesEXT& nodeProperty : nodeProperties) {
                const Pbr::NodeIndex_t nodeIndex = pbrModel->FindFirstNode(nodeProperty.uniqueName).value_or(Pbr::NodeIndex_npos);
                if (nodeIndex == Pbr::NodeIndex_npos) {
                    missingNodes++;
                }
                model.NodeIndices.push_back(nodeIndex);
            }
            model.NodeStates.resize(properties.animatableNodeCount);

            sample::Trace("Loaded render model {}: {} bytes, {} animatable nodes, {} not found in glTF",
                          id,
                          buffer.size(),
                          properties.animatableNodeCount,
                          missingNodes);

            model.Object = AddObject(std::make_shared<engine::PbrModelObject>(std::move(pbrModel)));
            model.Object->SetVisible(false);
            return model;
        }

        bool m_modelsDirty{true};
        std::vector<RenderModel> m_models;
    };
} // namespace

std::unique_ptr<engine::Scene> TryCreateControllerModelScene(engine::Context& context) {
    if (!context.Extensions.SupportsRenderModel || !context.Extensions.SupportsInteractionRenderModel) {
        return nullptr;
    }
    return std::make_unique<ControllerModelScene>(context);
}
