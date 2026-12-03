#pragma once

#include <QtCore/QCryptographicHash>
#include <QtCore/QFile>
#include <QtCore/QHash>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtSvg/QSvgRenderer>

namespace Mogram::IconTheme {

enum Variant {
	IosTelegram = 0,
	Sharp = 1,
	Rounded = 2,
};

[[nodiscard]] inline Variant Active() {
	const auto value = qEnvironmentVariableIntValue("MOGRAM_ICON_THEME");
	return (value == Sharp || value == Rounded) ? Variant(value) : IosTelegram;
}

namespace details {

[[nodiscard]] inline QByteArray SvgKey(const QByteArray &svg) {
	return 's' + QCryptographicHash::hash(svg, QCryptographicHash::Sha256);
}

[[nodiscard]] inline QByteArray RasterKey(const QImage &mask) {
	const auto image = mask.convertToFormat(QImage::Format_RGB32);
	auto bytes = QByteArray::number(image.width()) + 'x'
		+ QByteArray::number(image.height()) + ':';
	bytes.reserve(bytes.size() + image.width() * image.height());
	for (auto y = 0; y != image.height(); ++y) {
		const auto pixels = reinterpret_cast<const QRgb*>(image.constScanLine(y));
		for (auto x = 0; x != image.width(); ++x) {
			bytes.append(char(qBlue(pixels[x])));
		}
	}
	return 'p' + QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}

struct Artwork {
	QString sharp;
	QString rounded;
};

[[nodiscard]] inline const QHash<QByteArray, Artwork> &Registry() {
	static const auto registry = [] {
		auto result = QHash<QByteArray, Artwork>();
		auto file = QFile(QStringLiteral(":/mog-icons/map.tsv"));
		if (!file.open(QIODevice::ReadOnly)) {
			return result;
		}
		const auto resource = QStringLiteral(":/mog-icons/");
		while (!file.atEnd()) {
			const auto line = file.readLine().trimmed();
			if (line.startsWith('#')) {
				continue;
			}
			const auto record = line.split('\t');
			if (record.size() != 3) {
				continue;
			}
			const auto stock = resource + QString::fromUtf8(record[0]);
			const auto paths = Artwork{
				resource + QString::fromUtf8(record[1]),
				resource + QString::fromUtf8(record[2]),
			};
			if (stock.endsWith(QStringLiteral(".svg"))) {
				auto asset = QFile(stock);
				if (asset.open(QIODevice::ReadOnly)) {
					const auto key = SvgKey(asset.readAll());
					if (!result.contains(key)) {
						result.insert(key, paths);
					}
				}
			} else {
				const auto image = QImage(stock).convertToFormat(QImage::Format_RGB32);
				const auto add = [&](const QImage &mask) {
					const auto key = RasterKey(mask);
					if (!result.contains(key)) {
						result.insert(key, paths);
					}
				};
				if (!image.isNull()) {
					add(image);
					// The style compiler can attach an explicit size to a PNG mask.
					for (const auto size : { 16, 18, 20, 22, 24, 26, 28, 32 }) {
						if (image.size() != QSize(size, size)) {
							add(image.scaled(size, size,
								Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
						}
					}
				}
			}
		}
		return result;
	}();
	return registry;
}

} // namespace details

[[nodiscard]] inline QString Lookup(
		const QByteArray &maskBytes,
		const QImage &canonicalRaster,
		Variant variant) {
	if (variant == IosTelegram) {
		return {};
	}
	const auto svg = maskBytes.startsWith("SVG:");
	const auto key = svg
		? details::SvgKey(maskBytes.mid(maskBytes.startsWith("SVG:SIZE:") ? 17 : 4))
		: details::RasterKey(canonicalRaster);
	const auto &registry = details::Registry();
	const auto found = registry.constFind(key);
	if (found == registry.cend()) {
		return {};
	}
	return (variant == Sharp) ? found->sharp : found->rounded;
}

[[nodiscard]] inline QImage Render(
		const QString &asset,
		QSize pixelSize,
		qreal ratio,
		int inkPixels) {
	auto svg = QSvgRenderer(asset);
	if (!svg.isValid() || pixelSize.isEmpty()) {
		return {};
	}
	constexpr auto kSample = 96;
	auto sample = QImage(QSize(kSample, kSample), QImage::Format_ARGB32_Premultiplied);
	sample.fill(Qt::transparent);
	{
		auto painter = QPainter(&sample);
		svg.render(&painter, QRectF(sample.rect()));
	}
	auto ink = QRect();
	for (auto y = 0; y != sample.height(); ++y) {
		const auto pixels = reinterpret_cast<const QRgb*>(sample.constScanLine(y));
		for (auto x = 0; x != sample.width(); ++x) {
			if (qAlpha(pixels[x]) > 24) {
				ink = ink.united(QRect(x, y, 1, 1));
			}
		}
	}
	if (ink.isEmpty()) {
		return {};
	}
	auto mask = QImage(pixelSize, QImage::Format_ARGB32_Premultiplied);
	mask.setDevicePixelRatio(ratio);
	mask.fill(Qt::transparent);
	{
		auto painter = QPainter(&mask);
		painter.setRenderHint(QPainter::Antialiasing);
		const auto canvas = QRectF(QPointF(), QSizeF(pixelSize) / ratio);
		const auto usable = std::max(1., double(std::min(pixelSize.width(), pixelSize.height())) - 2. * ratio);
		const auto side = std::min(double(inkPixels), usable) * kSample
			/ (ratio * std::max(ink.width(), ink.height()));
		svg.render(&painter, QRectF(
			canvas.center() - QRectF(ink).center() * (side / kSample),
			QSizeF(side, side)));
		painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
		painter.fillRect(canvas, Qt::white);
	}
	return mask;
}

} // namespace Mogram::IconTheme
