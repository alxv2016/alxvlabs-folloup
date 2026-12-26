// A fake of TensorFlow Lite Micro (espressif/esp-tflite-micro), for the wake word's detector test
// (tests/host/wake_detector_test.cpp): the classes, calls and tensor fields wake_word.cpp uses, with no model run. The
// interpreter's input is `fake_tflm::g_input`'s shape and quantization, an Invoke() writes `fake_tflm::g_output_q`
// to its one output, and every construction, destruction, allocation and invocation is counted for the test to read.
// micro_allocator.h, micro_mutable_op_resolver.h, micro_resource_variable.h and schema/schema_generated.h include this.
#pragma once
#include <cstddef>
#include <cstdint>

#define TFLITE_SCHEMA_VERSION (3)

typedef enum { kTfLiteOk = 0, kTfLiteError = 1 } TfLiteStatus;
typedef enum { kTfLiteNoType = 0, kTfLiteFloat32 = 1, kTfLiteUInt8 = 3, kTfLiteInt8 = 9 } TfLiteType;
struct TfLiteIntArray {
    int size;
    int data[4];
};
struct TfLiteQuantizationParams {
    float scale;
    int32_t zero_point;
};
union TfLitePtrUnion {
    int8_t *int8;
    uint8_t *uint8;
};
struct TfLiteTensor {
    TfLiteType type;
    TfLiteIntArray *dims;
    TfLiteQuantizationParams params;
    TfLitePtrUnion data;
};

namespace fake_tflm {
inline int g_version = TFLITE_SCHEMA_VERSION;
inline const void *g_model_seen = nullptr;  // the flatbuffer GetModel() was given
inline int g_ops_added = 0;
inline uint8_t *g_arena = nullptr;          // what MicroAllocator::Create() was given
inline size_t g_arena_size = 0;
inline int g_variables = 0;                 // MicroResourceVariables::Create()'s count
inline bool g_allocate_fails = false;
inline int g_constructed = 0;
inline int g_destroyed = 0;
inline int g_invokes = 0;
inline TfLiteStatus g_invoke_status = kTfLiteOk;
inline size_t g_arena_used = 26540;
// The model's input: [1, stride, 40] int8, quantized as microWakeWord v2 trains it.
inline TfLiteIntArray g_input_dims{3, {1, 3, 40, 0}};
inline TfLiteTensor g_input{kTfLiteInt8, &g_input_dims, {26.f / 256.f, -128}, {nullptr}};
inline int8_t g_input_data[16 * 40] = {};
// The model's output: one probability, uint8 at 1/256 by default.
inline TfLiteIntArray g_output_dims{2, {1, 1, 0, 0}};
inline TfLiteTensor g_output{kTfLiteUInt8, &g_output_dims, {1.f / 256.f, 0}, {nullptr}};
inline uint8_t g_output_data[1] = {};
inline int32_t g_output_q = 0;  // what the next Invoke() writes, quantized
}  // namespace fake_tflm

namespace tflite {

struct Model {
    int version() const { return fake_tflm::g_version; }
};
inline const Model *GetModel(const void *flatbuffer)
{
    fake_tflm::g_model_seen = flatbuffer;
    static const Model model{};
    return &model;
}

class MicroOpResolver {};
template <unsigned N>
class MicroMutableOpResolver : public MicroOpResolver {
public:
    TfLiteStatus AddCallOnce() { return Add(); }
    TfLiteStatus AddVarHandle() { return Add(); }
    TfLiteStatus AddReadVariable() { return Add(); }
    TfLiteStatus AddAssignVariable() { return Add(); }
    TfLiteStatus AddReshape() { return Add(); }
    TfLiteStatus AddConcatenation() { return Add(); }
    TfLiteStatus AddStridedSlice() { return Add(); }
    TfLiteStatus AddConv2D() { return Add(); }
    TfLiteStatus AddDepthwiseConv2D() { return Add(); }
    TfLiteStatus AddSplitV() { return Add(); }
    TfLiteStatus AddFullyConnected() { return Add(); }
    TfLiteStatus AddLogistic() { return Add(); }
    TfLiteStatus AddQuantize() { return Add(); }

private:
    unsigned count_ = 0;
    TfLiteStatus Add()
    {
        ++fake_tflm::g_ops_added;
        return ++count_ <= N ? kTfLiteOk : kTfLiteError;  // the real resolver refuses past its size
    }
};

class MicroAllocator {
public:
    static MicroAllocator *Create(uint8_t *arena, size_t size)
    {
        fake_tflm::g_arena = arena;
        fake_tflm::g_arena_size = size;
        static MicroAllocator allocator;
        return &allocator;
    }
};

class MicroResourceVariables {
public:
    static MicroResourceVariables *Create(MicroAllocator *, int count)
    {
        fake_tflm::g_variables = count;
        static MicroResourceVariables variables;
        return &variables;
    }
};

class MicroInterpreter {
public:
    MicroInterpreter(const Model *, const MicroOpResolver &, MicroAllocator *, MicroResourceVariables *)
    {
        ++fake_tflm::g_constructed;
    }
    ~MicroInterpreter() { ++fake_tflm::g_destroyed; }
    TfLiteStatus AllocateTensors()
    {
        if (fake_tflm::g_allocate_fails) {
            return kTfLiteError;
        }
        fake_tflm::g_input.data.int8 = fake_tflm::g_input_data;
        fake_tflm::g_output.data.uint8 = fake_tflm::g_output_data;
        return kTfLiteOk;
    }
    TfLiteTensor *input(size_t) { return &fake_tflm::g_input; }
    TfLiteTensor *output(size_t) { return &fake_tflm::g_output; }
    TfLiteStatus Invoke()
    {
        ++fake_tflm::g_invokes;
        if (fake_tflm::g_output.type == kTfLiteUInt8) {
            fake_tflm::g_output_data[0] = static_cast<uint8_t>(fake_tflm::g_output_q);
        } else {
            reinterpret_cast<int8_t *>(fake_tflm::g_output_data)[0] = static_cast<int8_t>(fake_tflm::g_output_q);
        }
        return fake_tflm::g_invoke_status;
    }
    size_t arena_used_bytes() const { return fake_tflm::g_arena_used; }
};

}  // namespace tflite
