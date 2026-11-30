#pragma once

// A planar real scalar dataset drawn as an image with its axes (REQ-CHAT-20261128-022,
// RES-VIS-056): spectrograms (time against frequency), scalograms (time against the logarithm of
// the frequency), modal assurance matrices (mode against mode) and any other dataset on a
// planar grid whose frame names its axes ("<name>: x is <label>, y <label>"). Each pixel is the
// value read at its place by the dataset's own interpolation (visualization::sampleAt: values
// are interpolated, never colours) mapped through the colour scale; masked places stay empty.
// It draws the data it is given and nothing else.
#include "visualization/ColorMap.h"
#include "visualization/FieldDataset.h"

#include <QImage>
#include <QString>
#include <QWidget>

#include <memory>

class FieldImageWidget : public QWidget {
    Q_OBJECT
public:
    explicit FieldImageWidget(QWidget* parent = nullptr);

    // Refused (and nothing drawn) unless the dataset is a real scalar on a planar grid.
    resonant::Status setDataset(std::shared_ptr<const resonant::visualization::FieldDataset> dataset, std::size_t frame,
                                const resonant::visualization::ColorScale& resolved, const resonant::visualization::ColorMap& map);
    void clear();

    // The image of a dataset's frame at a size: row 0 the top (the largest y).
    static resonant::Result<QImage> image(const resonant::visualization::FieldDataset& dataset, std::size_t frame,
                                          const resonant::visualization::ColorScale& resolved, const resonant::visualization::ColorMap& map, QSize size);
    // The axis labels a frame names ("time (s)", "frequency (Hz)"); the y label of a logarithmic
    // axis says so. Empty when the frame does not name them.
    static std::pair<QString, QString> axisLabels(const std::string& frame);

    const QImage& currentImage() const { return image_; }
    const QString& xLabel() const { return xLabel_; }
    const QString& yLabel() const { return yLabel_; }
    QString titleText() const;
    QRect plotRect() const;

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    QSize sizeHint() const override { return {420, 300}; }
    QSize minimumSizeHint() const override { return {200, 140}; }

private:
    void rebuild();

    std::shared_ptr<const resonant::visualization::FieldDataset> dataset_;
    std::size_t frame_ = 0;
    resonant::visualization::ColorScale scale_;
    resonant::visualization::ColorMap map_;
    QImage image_;
    QString xLabel_, yLabel_;
};
