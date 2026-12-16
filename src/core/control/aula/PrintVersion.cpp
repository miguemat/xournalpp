#include "PrintVersion.h"

#include <algorithm>  // for clamp
#include <cmath>      // for pow, cbrt, hypot, atan2, cos, sin
#include <utility>    // for move
#include <vector>     // for vector

#include "control/aula/RegionFill.h"  // for FILL_OUTLINE_WIDTH
#include "model/Document.h"           // for Document
#include "model/Element.h"            // for Element, ELEMENT_STROKE...
#include "model/Layer.h"              // for Layer
#include "model/LineStyle.h"          // for LineStyle
#include "model/PageType.h"           // for PageType
#include "model/Stroke.h"             // for Stroke, StrokeTool
#include "model/XojPage.h"            // for XojPage

namespace xoj::aula::print {

namespace {
/// A color with less contrast than this on white is too light for paper
constexpr double TOO_LIGHT = 2.6;
/// The contrast that the darker ink gets (WCAG asks for 3 for lines and large text)
constexpr double TARGET = 3.2;
/// Below this chroma a color counts as white or gray
constexpr double GRAY_CHROMA = 0.035;

struct Lab {
    double L, a, b;
};

auto toLinear(double c) -> double { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); }
auto fromLinear(double c) -> double {
    c = std::clamp(c, 0.0, 1.0);
    return c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1 / 2.4) - 0.055;
}

/// Relative luminance of a color (linear RGB)
auto luminance(double r, double g, double b) -> double {
    return 0.2126 * toLinear(r) + 0.7152 * toLinear(g) + 0.0722 * toLinear(b);
}

/// sRGB (0..1) to OKLab
auto toOklab(double r, double g, double b) -> Lab {
    r = toLinear(r);
    g = toLinear(g);
    b = toLinear(b);
    const double l = std::cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
    const double m = std::cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
    const double s = std::cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    return {0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
            1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
            0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s};
}

/// OKLab to linear RGB (may be out of the 0..1 range)
void toLinearRgb(const Lab& c, double& r, double& g, double& b) {
    const double l = std::pow(c.L + 0.3963377774 * c.a + 0.2158037573 * c.b, 3);
    const double m = std::pow(c.L - 0.1055613458 * c.a - 0.0638541728 * c.b, 3);
    const double s = std::pow(c.L - 0.0894841775 * c.a - 1.2914855480 * c.b, 3);
    r = 4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s;
    g = -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s;
    b = -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s;
}

/// The color with lightness L, chroma C and hue h (OKLCH), with less chroma if needed to fit in sRGB
auto fromOklch(double L, double C, double h, uint8_t alpha) -> Color {
    double r = 0, g = 0, b = 0;
    for (int i = 0; i < 40; ++i) {
        toLinearRgb({L, C * std::cos(h), C * std::sin(h)}, r, g, b);
        constexpr double EPS = 0.001;
        if (r >= -EPS && r <= 1 + EPS && g >= -EPS && g <= 1 + EPS && b >= -EPS && b <= 1 + EPS) {
            break;
        }
        C *= 0.93;
    }
    auto to8 = [](double v) { return static_cast<uint8_t>(std::lround(fromLinear(v) * 255)); };
    return Color(to8(r), to8(g), to8(b), alpha);
}

constexpr double PI = 3.14159265358979323846;
}  // namespace

auto contrastOnWhite(Color c) -> double {
    return 1.05 / (luminance(c.red / 255.0, c.green / 255.0, c.blue / 255.0) + 0.05);
}

auto inkForWhitePaper(Color c) -> Color {
    if (contrastOnWhite(c) >= TOO_LIGHT) {
        return c;
    }
    const Lab lab = toOklab(c.red / 255.0, c.green / 255.0, c.blue / 255.0);
    const double chroma = std::hypot(lab.a, lab.b);

    if (chroma < GRAY_CHROMA) {
        // White chalk becomes (almost) black ink and light gray becomes gray: the lighter, the darker
        const double L = std::clamp(0.25 + (1 - lab.L) * 1.4, 0.0, 1.0);
        return fromOklch(L, 0, 0, c.alpha);
    }

    double hue = std::atan2(lab.b, lab.a) * 180 / PI;
    if (hue < 0) {
        hue += 360;
    }
    if (hue > 85 && hue < 115) {
        // Dark yellow looks olive: move it a bit towards gold
        hue = hue - (hue - 85) * 0.6 - 4;
    }
    const double h = hue * PI / 180;
    const double C = std::max(chroma * 1.25, 0.09);

    // The lightest version of the color that is dark enough (the contrast grows when the lightness goes down)
    double lo = 0.2, hi = lab.L;
    for (int i = 0; i < 30; ++i) {
        const double mid = (lo + hi) / 2;
        if (contrastOnWhite(fromOklch(mid, C, h, c.alpha)) >= TARGET) {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    return fromOklch(lo, C, h, c.alpha);
}

void convertPage(XojPage& page) {
    const PageType type = page.getBackgroundType();
    if (!type.isPdfPage() && !type.isImagePage()) {
        // The rulings follow the paper: on white paper they get their normal colors again
        page.setBackgroundColor(Colors::white);
    }

    for (Layer* layer: page.getLayers()) {
        for (auto& e: layer->getElements()) {
            switch (e->getType()) {
                case ELEMENT_STROKE: {
                    auto* s = dynamic_cast<Stroke*>(e.get());
                    if (s->getLineStyle().isChalk()) {
                        LineStyle plain = s->getLineStyle();
                        plain.setChalk(false);
                        s->setLineStyle(plain);
                    }
                    // Highlighters and paint bucket fills are light on purpose: on white paper they still show
                    const bool bucketFill = s->getFill() != -1 && s->getWidth() <= 2 * fill::FILL_OUTLINE_WIDTH;
                    if (s->getToolType() != StrokeTool::HIGHLIGHTER && !bucketFill) {
                        s->setColor(inkForWhitePaper(s->getColor()));
                    }
                    break;
                }
                case ELEMENT_TEXT:
                case ELEMENT_LINK:
                    e->setColor(inkForWhitePaper(e->getColor()));
                    break;
                default:
                    // Images and LaTeX keep their original colors
                    break;
            }
        }
    }
}

auto makePrintVersion(Document& doc, DocumentHandler* handler) -> std::unique_ptr<Document> {
    std::vector<PageRef> pages;
    doc.lock_shared();
    pages.reserve(doc.getPageCount());
    for (size_t i = 0; i < doc.getPageCount(); ++i) {
        PageRef copy(doc.getPage(i)->clone());
        convertPage(*copy);
        pages.push_back(std::move(copy));
    }
    auto result = doc.copyWithPages(handler, std::move(pages));
    doc.unlock_shared();
    return result;
}

}  // namespace xoj::aula::print
