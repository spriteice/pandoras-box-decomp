#include "game/actionMap.h"
#include "game/libc.h"

Class_002BAFC0::Class_002BAFC0(Pad *pad, const ActionMapConfig *config)
    : controller(pad), config(config), actions(0), previousActions(0), sequenceActions(0) {
    axes = new float[this->config->axisCount];
    previousAxes = new float[this->config->axisCount];
    func_0028943C(axes, 0, this->config->axisCount * sizeof(float));
    func_0028943C(previousAxes, 0, this->config->axisCount * sizeof(float));
}

Class_002BAFC0::~Class_002BAFC0() {
    delete[] axes;
    delete[] previousAxes;
}

void Class_002BAFC0::SetConfig(const ActionMapConfig *config) {
    this->config = config;
}

void Class_002BAFC0::Slot2() {
    unsigned int count = config->axisCount;
    for (unsigned int i = 0; i < count; i++) {
        previousAxes[i] = axes[i];
        axes[i] = 0.0f;
    }
    previousActions = actions;
    actions = 0;
    sequenceActions = 0;

    const AxisBinding *axis = config->axisBindings;
    for (int i = config->axisBindingCount; i; i--, axis++) {
        int value = controller->values[axis->value] - axis->centre;
        if (axis->table) {
            axes[axis->axis] = axis->table[value];
        } else {
            // The padded start of this branch shows the assert.
            GAME_ASSERT();
            if (value > axis->range) {
                value = axis->range;
            }
            if (value < 0) {
                value = 0;
            }
            axes[axis->axis] += axis->base + value * axis->scale / axis->range;
        }
    }

    const ButtonBinding *button = config->buttonBindings;
    for (int i = config->buttonBindingCount; i; i--, button++) {
        switch (button->kind) {
        case BUTTON_HELD:
            if (controller->buttons & (1 << button->button)) {
                actions |= 1 << button->action;
            }
            break;
        case BUTTON_PRESSED:
            if (controller->Pressed(1 << button->button)
                && !(previousActions & (1 << button->action))) {
                actions |= 1 << button->action;
            }
            break;
        }
    }

    const SequenceBinding *sequence = config->sequences;
    for (int i = config->sequenceCount; i; i--, sequence++) {
        if (controller->FindSequence(sequence->history)) {
            sequenceActions |= 1 << sequence->action;
        }
    }

    for (unsigned int i = 0; i < config->axisCount; i++) {
        if (axes[i] < config->axisLimits[i].minimum) {
            axes[i] = config->axisLimits[i].minimum;
        }
        if (axes[i] > config->axisLimits[i].maximum) {
            axes[i] = config->axisLimits[i].maximum;
        }
    }
}
