#include "AbstractFrameGrabber.h"

void AbstractFrameGrabber::setSeekToKeyFrame(bool enabled) {
    seekToKeyFrame_ = enabled;
}

void AbstractFrameGrabber::setCorrectAspectRatio(bool enabled) {
    correctAspectRatio_ = enabled;
}

std::string AbstractFrameGrabber::error() const {
    return error_;
}

void AbstractFrameGrabber::abort() {

}

std::optional<AbstractFrameGrabber::StreamInfo> AbstractFrameGrabber::getInfo() {
    return std::nullopt;
}
