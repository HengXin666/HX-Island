// xdg-activation token source hook (activation.h)
#include "activation.h"

#include <QPointer>

namespace island {

namespace {
ActivationTokenSource &source() {
    static ActivationTokenSource s;
    return s;
}
} // namespace

void setActivationTokenSource(ActivationTokenSource s) { source() = std::move(s); }

void requestActivationToken(QObject *context, ActivationTokenDone done) {
    if (!done)
        return;
    if (!source()) {
        done(QString());
        return;
    }
    source()([ctx = QPointer<QObject>(context), done = std::move(done)](const QString &token) {
        if (ctx)
            done(token);
    });
}

} // namespace island
