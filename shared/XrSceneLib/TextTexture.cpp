// Copyright (c) Microsoft Corporation.
// Licensed under the MIT License.

#include "pch.h"
#include <pbr/PbrMaterial.h>
#include "TextTexture.h"

namespace {
    constexpr DXGI_FORMAT TextFormat = DXGI_FORMAT_B8G8R8A8_UNORM;

    winrt::com_ptr<IDWriteTextFormat> CreateTextFormat(IDWriteFactory* dwriteFactory, const engine::TextTextureInfo& textInfo) {
        winrt::com_ptr<IDWriteTextFormat> textFormat;
        CHECK_HRCMD(dwriteFactory->CreateTextFormat(textInfo.FontName,
                                                    nullptr,
                                                    DWRITE_FONT_WEIGHT_NORMAL,
                                                    DWRITE_FONT_STYLE_NORMAL,
                                                    DWRITE_FONT_STRETCH_NORMAL,
                                                    textInfo.FontSize,
                                                    L"en-US",
                                                    textFormat.put()));
        CHECK_HRCMD(textFormat->SetTextAlignment(textInfo.TextAlignment));
        CHECK_HRCMD(textFormat->SetParagraphAlignment(textInfo.ParagraphAlignment));
        return textFormat;
    }

    // The text is laid out in the texture minus the margin on each side.
    winrt::com_ptr<IDWriteTextLayout> CreateTextLayout(IDWriteFactory* dwriteFactory,
                                                       IDWriteTextFormat* textFormat,
                                                       const engine::TextTextureInfo& textInfo,
                                                       const std::wstring& wtext) {
        winrt::com_ptr<IDWriteTextLayout> textLayout;
        CHECK_HRCMD(dwriteFactory->CreateTextLayout(wtext.c_str(),
                                                    (UINT32)wtext.size(),
                                                    textFormat,
                                                    std::max(0.f, textInfo.Width - textInfo.Margin * 2),
                                                    std::max(0.f, textInfo.Height - textInfo.Margin * 2),
                                                    textLayout.put()));
        return textLayout;
    }
} // namespace

engine::TextLayoutMetrics engine::MeasureText(const TextTextureInfo& textInfo, const char* text, const std::vector<size_t>& offsets) {
    winrt::com_ptr<IDWriteFactory> dwriteFactory;
    CHECK_HRCMD(DWriteCreateFactory(
        DWRITE_FACTORY_TYPE_SHARED, winrt::guid_of<IDWriteFactory>(), reinterpret_cast<IUnknown**>(dwriteFactory.put_void())));
    const winrt::com_ptr<IDWriteTextFormat> textFormat = CreateTextFormat(dwriteFactory.get(), textInfo);

    const std::string utf8Text = text ? text : "";
    const winrt::com_ptr<IDWriteTextLayout> textLayout =
        CreateTextLayout(dwriteFactory.get(), textFormat.get(), textInfo, xr::utf8_to_wide(utf8Text));

    DWRITE_TEXT_METRICS textMetrics{};
    CHECK_HRCMD(textLayout->GetMetrics(&textMetrics));

    // Line metrics are used instead of HitTestTextPosition(), which is not implemented by Wine.
    std::vector<DWRITE_LINE_METRICS> lineMetrics(textMetrics.lineCount);
    UINT32 lineCount = 0;
    CHECK_HRCMD(textLayout->GetLineMetrics(lineMetrics.data(), (UINT32)lineMetrics.size(), &lineCount));
    lineMetrics.resize(lineCount);

    TextLayoutMetrics metrics{};
    metrics.Height = textMetrics.top + textMetrics.height + textInfo.Margin * 2;
    for (const size_t offset : offsets) {
        // DirectWrite positions are in UTF-16 code units.
        const UINT32 position = (UINT32)xr::utf8_to_wide(utf8Text.substr(0, std::min(offset, utf8Text.size()))).size();

        float lineTop = textMetrics.top;
        float lineHeight = 0;
        UINT32 lineStart = 0;
        for (const DWRITE_LINE_METRICS& line : lineMetrics) {
            lineHeight = line.height;
            if (position < lineStart + line.length || &line == &lineMetrics.back()) {
                break;
            }
            lineStart += line.length;
            lineTop += line.height;
        }
        metrics.LineCenters.push_back(textInfo.Margin + lineTop + lineHeight / 2);
    }

    return metrics;
}

engine::TextTexture::TextTexture(Context& context, TextTextureInfo textInfo)
    : m_textInfo(std::move(textInfo)) {
    const winrt::com_ptr<ID3D11Device> device = context.Device;
    const winrt::com_ptr<ID3D11DeviceContext> deviceContext = context.DeviceContext;

    D2D1_FACTORY_OPTIONS options{};
    CHECK_HRCMD(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, winrt::guid_of<ID2D1Factory2>(), &options, m_d2dFactory.put_void()));
    CHECK_HRCMD(DWriteCreateFactory(
        DWRITE_FACTORY_TYPE_SHARED, winrt::guid_of<IDWriteFactory2>(), reinterpret_cast<IUnknown**>(m_dwriteFactory.put_void())));

    const winrt::com_ptr<IDXGIDevice> dxgiDevice = device.as<IDXGIDevice>();
    if (SUCCEEDED(m_d2dFactory->CreateDevice(dxgiDevice.get(), m_d2dDevice.put()))) {
        CHECK_HRCMD(m_d2dDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, m_d2dContext.put()));

        //
        // Create text format.
        //
        m_textFormat = CreateTextFormat(m_dwriteFactory.get(), m_textInfo);

        CHECK_HRCMD(m_d2dFactory->CreateDrawingStateBlock(m_stateBlock.put()));
    }

    //
    // Set up 2D rendering modes.
    //
    const D2D1_BITMAP_PROPERTIES1 bitmapProperties = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                                                                             D2D1::PixelFormat(TextFormat, D2D1_ALPHA_MODE_PREMULTIPLIED));

    const auto texDesc = CD3D11_TEXTURE2D_DESC(TextFormat,
                                               m_textInfo.Width,
                                               m_textInfo.Height,
                                               1,
                                               1,
                                               D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE,
                                               D3D11_USAGE_DEFAULT,
                                               0,
                                               1,
                                               0,
                                               0);
    CHECK_HRCMD(device->CreateTexture2D(&texDesc, nullptr, m_textDWriteTexture.put()));

    if (m_d2dContext) {
        winrt::com_ptr<IDXGISurface> dxgiPerfBuffer = m_textDWriteTexture.as<IDXGISurface>();
        CHECK_HRCMD(m_d2dContext->CreateBitmapFromDxgiSurface(dxgiPerfBuffer.get(), &bitmapProperties, m_d2dTargetBitmap.put()));

        m_d2dContext->SetTarget(m_d2dTargetBitmap.get());
        m_d2dContext->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        m_d2dContext->SetTransform(D2D1::Matrix3x2F::Identity());

        const auto& foreground = m_textInfo.Foreground;
        const D2D1::ColorF brushColor(foreground.x, foreground.y, foreground.z, foreground.w);
        CHECK_HRCMD(m_d2dContext->CreateSolidColorBrush(brushColor, m_brush.put()));
    }
}

void engine::TextTexture::Draw(const char* text) {
    if (m_d2dContext) {
        m_d2dContext->SaveDrawingState(m_stateBlock.get());

        m_d2dContext->BeginDraw();

        const auto& background = m_textInfo.Background;
        m_d2dContext->Clear(D2D1::ColorF(background.x, background.y, background.z, background.w));

        const UINT32 textLength = text ? static_cast<UINT32>(strlen(text)) : 0;
        if (textLength > 0) {
            // Use the same layout as MeasureText().
            const winrt::com_ptr<IDWriteTextLayout> textLayout =
                CreateTextLayout(m_dwriteFactory.get(), m_textFormat.get(), m_textInfo, xr::utf8_to_wide(text));
            m_d2dContext->DrawTextLayout(D2D1::Point2F(m_textInfo.Margin, m_textInfo.Margin), textLayout.get(), m_brush.get());
        }

        m_d2dContext->EndDraw();

        m_d2dContext->RestoreDrawingState(m_stateBlock.get());
    }
}

ID3D11Texture2D* engine::TextTexture::Texture() const {
    return m_textDWriteTexture.get();
}

std::shared_ptr<Pbr::Material> engine::TextTexture::CreatePbrMaterial(const Pbr::Resources& pbrResources) const {
    auto material = Pbr::Material::CreateFlat(pbrResources, Pbr::RGBA::White);

    winrt::com_ptr<ID3D11ShaderResourceView> textSrv;
    CHECK_HRCMD(pbrResources.GetDevice()->CreateShaderResourceView(Texture(), nullptr, textSrv.put()));

    material->SetTexture(Pbr::ShaderSlots::BaseColor, textSrv.get());
    material->SetAlphaBlended(true);

    return material;
}
