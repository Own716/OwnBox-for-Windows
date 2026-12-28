#pragma once
#include <QDialog>
#include <QScreen>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QScrollBar>

namespace DesktopLayout {
    inline QSize available(QDialog *dialog) {
        const auto *parent = dialog->parentWidget();
        return (parent ? parent->screen() : dialog->screen())->availableGeometry().size() - QSize(24, 48);
    }

    // Preserve the last row of actions. Leave normal-sized layouts alone.
    inline void fitWithFooter(QDialog *dialog, QVBoxLayout *layout) {
        const auto room = available(dialog);
        auto want = dialog->sizeHint();
        if (room.expandedTo(dialog->minimumSizeHint()) != room && layout->count() > 1) {
            auto *scroll = new QScrollArea(dialog);
            auto *body = new QWidget(scroll);
            auto *column = new QVBoxLayout(body);
            column->setContentsMargins(0, 0, 0, 0);
            while (layout->count() > 1) {
                auto *item = layout->takeAt(0);
                if (auto *child = item->widget()) {
                    column->addWidget(child);
                    delete item;
                } else if (auto *nested = item->layout()) {
                    column->addLayout(nested);
                } else {
                    column->addItem(item);
                }
            }
            scroll->setFrameShape(QFrame::NoFrame);
            scroll->setWidgetResizable(true);
            scroll->setWidget(body);
            layout->insertWidget(0, scroll, 1);
            want.rwidth() += scroll->verticalScrollBar()->sizeHint().width();
        }
        dialog->resize(want.boundedTo(room));
    }
}
