#pragma once

#include "include/database/entities/RouteProfile.h"
#include <QByteArray>
#include <memory>

namespace Configs {
    // A preview owns the decoded objects. Commit never reopens a potentially changed file.
    class MobileBackup final {
    public:
        static constexpr int MaxBytes = 32 * 1024 * 1024;
        explicit MobileBackup(bool chinese);
        ~MobileBackup();
        MobileBackup(const MobileBackup &) = delete;
        MobileBackup &operator=(const MobileBackup &) = delete;

        bool read(const QByteArray &bytes);
        bool commit();
        QString error() const;
        QString summary() const;
        QString details() const;
        bool hasWarnings() const;

    private:
        struct Plan;
        std::unique_ptr<Plan> plan;
    };
}
