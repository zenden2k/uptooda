#ifndef ABSTRACTVIDEOFRAME_H
#define ABSTRACTVIDEOFRAME_H

#include <string>
#include <memory>

#include "Core/Images/AbstractImage.h"

class AbstractVideoFrame
{
public:
    AbstractVideoFrame();
    virtual ~AbstractVideoFrame() = default;
    virtual bool saveToFile(const std::string& fileName) const;
    void setPixelAspectRatio(double ratio);
    virtual int getWidth() const;
    virtual int getHeight() const;
    int64_t getTime() const;
    virtual std::unique_ptr<AbstractImage> toImage() const;
protected:
    bool correctImageAspectRatio(AbstractImage& image) const;
    int width_;
    int height_;
    int64_t time_;

private:
    int correctedWidth_ = 0;
};

#endif // ABSTRACTVIDEOFRAME_H
