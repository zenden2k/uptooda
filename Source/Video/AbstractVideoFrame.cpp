#include "AbstractVideoFrame.h"

#include <cmath>
#include <limits>
#include "Core/Images/AbstractImage.h"
#include "Core/Logging.h"

AbstractVideoFrame::AbstractVideoFrame() : width_(0), height_(0), time_(0) {
}

int AbstractVideoFrame::getWidth() const {
    return correctedWidth_ ? correctedWidth_ : width_;
}

void AbstractVideoFrame::setPixelAspectRatio(double ratio) {
    const double width = std::round(width_ * ratio);
    correctedWidth_ = width >= 1 && width <= (std::numeric_limits<int>::max)() ? static_cast<int>(width) : 0;
}

bool AbstractVideoFrame::correctImageAspectRatio(AbstractImage& image) const {
    return getWidth() == width_ || image.resize(getWidth(), height_);
}

bool AbstractVideoFrame::saveToFile(const std::string& fileName) const {
    auto image = toImage();
    return image && image->saveToFile(fileName);
}

int AbstractVideoFrame::getHeight() const {
    return height_;
}

int64_t AbstractVideoFrame::getTime() const {
    return time_;
}

std::unique_ptr<AbstractImage> AbstractVideoFrame::toImage() const {
    LOG(ERROR) << "toImage not implemented";
    return nullptr;
}
