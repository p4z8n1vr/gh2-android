#pragma once

#include "host/frontend.h"

namespace gh2
{
    class GlesFrontend final : public PS2Runtime::HostFrontend
    {
    public:
        explicit GlesFrontend(RenderSize renderSize = {});
        ~GlesFrontend() override;

        bool initialize(PS2Runtime &runtime, const char *title) override;
        bool frame(PS2Runtime &runtime) override;
        void shutdown(PS2Runtime &runtime) override;

    private:
        struct State;
        std::unique_ptr<State> m_state;
        RenderSize m_renderSize;
    };
}
