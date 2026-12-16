// Copyright (c) Microsoft Corporation.
// Licensed under the MIT License.

#pragma once

#include <optional>

#include "Object.h"
#include "Context.h"

namespace engine {

    enum class LayerGrouping {
        Underlay, // Behind all projection layers
        Overlay   // In front of all projection layers
    };

    struct CylinderLayerParams {
        float Radius;
        float CentralAngle; // radians
        float AspectRatio;  // width / height
    };

    struct QuadLayerObject : public Object {
        XrSwapchainSubImage Image;

        // When set, the layer is submitted as a cylinder (XR_KHR_composition_layer_cylinder) and the object's scale is ignored.
        std::optional<CylinderLayerParams> Cylinder;

        XrSpace Space{XR_NULL_HANDLE};
        XrCompositionLayerFlags CompositionLayerFlags{};
        XrEyeVisibility EyeVisibility{XR_EYE_VISIBILITY_BOTH};
        LayerGrouping LayerGroup = LayerGrouping::Overlay;
        DirectX::XMFLOAT4 ColorScale = {1, 1, 1, 1};
        DirectX::XMFLOAT4 ColorBias = {0, 0, 0, 0};
    };

    std::shared_ptr<QuadLayerObject> CreateQuadLayerObject(XrSpace space, XrSwapchainSubImage image);

} // namespace engine
