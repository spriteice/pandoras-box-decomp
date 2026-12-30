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
