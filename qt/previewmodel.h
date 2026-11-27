#pragma once

#include <QAbstractListModel>
#include <QQuickImageProvider>
#include <QUrl>
#include <vector>

// The demonstration data source implements the session interface used by QML.
// A Qt adapter for the engine can supply the same roles and commands.
class PreviewModel final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int currentRow READ currentRow NOTIFY selectionChanged)
    Q_PROPERTY(QString currentId READ currentId NOTIFY selectionChanged)
    Q_PROPERTY(QString title READ title NOTIFY selectionChanged)
    Q_PROPERTY(QUrl frameSource READ frameSource NOTIFY selectionChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString error READ error NOTIFY statusChanged)

public:
    enum Role { AssetId = Qt::UserRole + 1, DisplayName, ThumbnailSource };
    static constexpr int assetCount = 50000;

    using QAbstractListModel::QAbstractListModel;
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return rowCount(); }
    int currentRow() const { return currentRow_; }
    QString currentId() const;
    QString title() const;
    QUrl frameSource() const;
    QString status() const { return error_.isEmpty() ? QStringLiteral("ready") : QStringLiteral("error"); }
    QString error() const { return error_; }

    Q_INVOKABLE void openRow(int row);
    Q_INVOKABLE void step(int offset);
    Q_INVOKABLE void closePhoto();
    Q_INVOKABLE void search(const QString &text);

signals:
    void countChanged();
    void selectionChanged();
    void statusChanged();

private:
    int assetAt(int row) const;
    int currentRow_ = -1;
    bool filtered_ = false;
    QString error_;
    std::vector<int> matches_;
};

class PreviewImages final : public QQuickImageProvider {
public:
    PreviewImages();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};
