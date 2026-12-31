#include <quickjs.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "gengine/core/log.hh"
#include "gengine/scene/component_registry.hh"
#include "gengine/scene/components.hh"
#include "gengine/scripting/script_runtime.hh"
#include "input_names.hh"
#include "quickjs_values.hh"

namespace ge::scripting {
    namespace {
        using Clock = std::chrono::steady_clock;
        using scene::Entity;
        using scene::World;

        // An Entity object in JavaScript stores the handle itself in its opaque pointer. It is never null, as a
        // valid handle's generation is not 0.
        void* pack(Entity entity) {
            const std::uintptr_t bits = (std::uintptr_t{entity.generation} << 32U) | entity.index;
            return reinterpret_cast<void*>(bits);  // NOLINT(performance-no-int-to-ptr): never dereferenced
        }
        Entity unpack(const void* opaque) {
            const auto bits = reinterpret_cast<std::uintptr_t>(opaque);
            return Entity{.index = static_cast<u32>(bits), .generation = static_cast<u32>(bits >> 32U)};
        }

        enum class Query : std::uint8_t { Down, Pressed, Released };

        class QuickJsRuntime final : public ScriptRuntime {
        public:
            explicit QuickJsRuntime(const ScriptRuntimeConfig& config) : config_(config) {}
            ~QuickJsRuntime() override;
            QuickJsRuntime(const QuickJsRuntime&) = delete;
            QuickJsRuntime& operator=(const QuickJsRuntime&) = delete;
            QuickJsRuntime(QuickJsRuntime&&) = delete;
            QuickJsRuntime& operator=(QuickJsRuntime&&) = delete;

            Result<void> init();
            Result<void> load(const Guid& guid, std::string_view name, std::string_view code) override;
            [[nodiscard]] bool loaded(const Guid& guid) const override { return modules_.contains(guid); }
            std::vector<std::string> update(World& world, f32 dt, const InputState& input) override;

        private:
            struct Module {
                std::string name;
                JsValue constructor;
            };
            struct Instance {
                Entity entity;
                Guid script;
                JsValue object;
                bool failed = false;
            };
            struct Rejection {
                JsValue promise;
                JsValue reason;
            };

            static QuickJsRuntime& from(JSContext* context) {
                return *static_cast<QuickJsRuntime*>(JS_GetContextOpaque(context));
            }

            // The functions that scripts call.
            template <const auto& Names, Query query>
            static JSValue js_button(JSContext* context, JSValueConst self, int argc, JSValueConst* argv);
            template <auto X, auto Y>
            static JSValue js_point(JSContext* context, JSValueConst self, int argc, JSValueConst* argv);
            static JSValue js_get(JSContext* context, JSValueConst self, int argc, JSValueConst* argv);
            static JSValue js_set(JSContext* context, JSValueConst self, int argc, JSValueConst* argv);
            static JSValue js_has(JSContext* context, JSValueConst self, int argc, JSValueConst* argv);
            static JSValue js_find_entity(JSContext* context, JSValueConst self, int argc, JSValueConst* argv);
            static JSValue js_console(JSContext* context, JSValueConst self, int argc, JSValueConst* argv, int level);
            static int init_module(JSContext* context, JSModuleDef* module);

            static int on_interrupt(JSContext* context, void* opaque);
            static void on_rejection(JSContext* context, JSValueConst promise, JSValueConst reason, bool is_handled,
                                     void* opaque);

            // The entity and component of a call such as entity.get("Transform"). Empty with an exception pending.
            struct Target {
                Entity entity;
                const scene::ComponentType* type = nullptr;
            };
            std::optional<Target> target(JSValueConst self, int argc, JSValueConst* argv);
            JSValue new_entity(Entity entity);
            void add_function(JSValueConst object, const char* name, JSCFunction* function, int parameters);

            // Before every call into JavaScript: starts the time limit.
            void begin_call();
            // The pending exception, or the time limit if that caused it.
            std::string take_error();

            void drop_stale_instances();
            Result<void> update_instance(Instance& instance, f32 dt);
            Result<void> construct(Instance& instance);
            [[nodiscard]] std::string label(const Instance& instance) const;
            void run_pending_jobs(std::vector<std::string>& errors);
            void report_rejections(std::vector<std::string>& errors);

            ScriptRuntimeConfig config_;
            JSRuntime* runtime_ = nullptr;
            JSContext* context_ = nullptr;
            JSClassID entity_class_ = 0;
            Clock::time_point deadline_;
            bool timed_out_ = false;
            bool stopped_ = false;
            const InputState* input_ = nullptr;  // only during update()
            World* world_ = nullptr;             // only during update()
            std::unordered_map<Guid, Module> modules_;
            std::unordered_map<void*, Instance> instances_;  // by packed entity
            std::vector<Rejection> rejections_;
            std::unordered_set<std::string> reported_rejections_;
        };

        QuickJsRuntime::~QuickJsRuntime() {
            // All values must be gone before the context they belong to.
            rejections_.clear();
            instances_.clear();
            modules_.clear();
            if (context_ != nullptr) {
                JS_FreeContext(context_);
            }
            if (runtime_ != nullptr) {
                JS_FreeRuntime(runtime_);
            }
        }

        Result<void> QuickJsRuntime::init() {
            runtime_ = JS_NewRuntime();
            context_ = runtime_ != nullptr ? JS_NewContext(runtime_) : nullptr;
            if (context_ == nullptr) {
                return make_error(ErrorCode::PlatformError, "cannot create the JavaScript engine");
            }
            JS_SetContextOpaque(context_, this);
            JS_SetMemoryLimit(runtime_, config_.memory_limit);
            JS_SetInterruptHandler(runtime_, on_interrupt, this);
            JS_SetHostPromiseRejectionTracker(runtime_, on_rejection, this);

            const JSClassDef entity_class{.class_name = "Entity"};
            JS_NewClassID(runtime_, &entity_class_);
            JS_NewClass(runtime_, entity_class_, &entity_class);
            const JSValue prototype = JS_NewObject(context_);
            add_function(prototype, "get", js_get, 1);
            add_function(prototype, "set", js_set, 2);
            add_function(prototype, "has", js_has, 1);
            JS_SetClassProto(context_, entity_class_, prototype);

            JSModuleDef* module = JS_NewCModule(context_, "gengine", init_module);
            if (module == nullptr || JS_AddModuleExport(context_, module, "findEntity") < 0 ||
                JS_AddModuleExport(context_, module, "input") < 0) {
                return make_error(ErrorCode::PlatformError, "cannot create the gengine module: {}",
                                  take_exception(context_));
            }

            const JSValue console = JS_NewObject(context_);
            for (const auto& [name, level] :
                 {std::pair{"log", LogLevel::Info}, {"warn", LogLevel::Warn}, {"error", LogLevel::Error}}) {
                JS_SetPropertyStr(context_, console, name,
                                  JS_NewCFunctionMagic(context_, js_console, name, 0, JS_CFUNC_generic_magic,
                                                       static_cast<int>(level)));
            }
            const JsValue global{context_, JS_GetGlobalObject(context_)};
            JS_SetPropertyStr(context_, global.get(), "console", console);
            return {};
        }

        void QuickJsRuntime::add_function(JSValueConst object, const char* name, JSCFunction* function,
                                          int parameters) {
            JS_SetPropertyStr(context_, object, name, JS_NewCFunction(context_, function, name, parameters));
        }

        int QuickJsRuntime::init_module(JSContext* context, JSModuleDef* module) {
            if (JS_SetModuleExport(context, module, "findEntity",
                                   JS_NewCFunction(context, js_find_entity, "findEntity", 1)) < 0) {
                return -1;
            }
            auto& runtime = from(context);
            const JSValue input = JS_NewObject(context);
            if (JS_IsException(input)) return -1;
            runtime.add_function(input, "isDown", js_button<kKeys, Query::Down>, 1);
            runtime.add_function(input, "wasPressed", js_button<kKeys, Query::Pressed>, 1);
            runtime.add_function(input, "wasReleased", js_button<kKeys, Query::Released>, 1);
            runtime.add_function(input, "mouseButtonDown", js_button<kMouseButtons, Query::Down>, 1);
            runtime.add_function(input, "mouseButtonPressed", js_button<kMouseButtons, Query::Pressed>, 1);
            runtime.add_function(input, "mouseButtonReleased", js_button<kMouseButtons, Query::Released>, 1);
            runtime.add_function(input, "mousePosition", js_point<&InputState::mouse_x, &InputState::mouse_y>, 0);
            runtime.add_function(input, "mouseDelta", js_point<&InputState::mouse_delta_x, &InputState::mouse_delta_y>,
                                 0);
            runtime.add_function(input, "scrollDelta",
                                 js_point<&InputState::scroll_delta_x, &InputState::scroll_delta_y>, 0);
            return JS_SetModuleExport(context, module, "input", input);
        }

        template <const auto& Names, Query query>
        JSValue QuickJsRuntime::js_button(JSContext* context, JSValueConst /*self*/, int argc, JSValueConst* argv) {
            const auto* input = from(context).input_;
            if (input == nullptr) {
                return throw_type_error(context, "input can only be used from a constructor or update");
            }
            const std::span<JSValueConst> args(argv, static_cast<std::size_t>(argc));
            if (args.empty() || !JS_IsString(args.front())) {
                return throw_type_error(context, "expected a key or mouse button name");
            }
            const auto name = to_text(context, args.front());
            if (!name) return JS_EXCEPTION;
            for (const auto& entry : Names) {
                if (entry.name != *name) continue;
                if constexpr (query == Query::Down) return JS_NewBool(context, input->is_down(entry.button));
                if constexpr (query == Query::Pressed) return JS_NewBool(context, input->was_pressed(entry.button));
                return JS_NewBool(context, input->was_released(entry.button));
            }
            constexpr auto kind = std::is_same_v<decltype(Names.front().button), Key> ? "key" : "mouse button";
            return throw_type_error(context, std::format("unknown {}: {}", kind, *name));
        }

        template <auto X, auto Y>
        JSValue QuickJsRuntime::js_point(JSContext* context, JSValueConst /*self*/, int /*argc*/,
                                         JSValueConst* /*argv*/) {
            const auto* input = from(context).input_;
            if (input == nullptr) {
                return throw_type_error(context, "input can only be used from a constructor or update");
            }
            return point_to_js(context, (input->*X)(), (input->*Y)());
        }

        int QuickJsRuntime::on_interrupt(JSContext* /*context*/, void* opaque) {
            auto& self = *static_cast<QuickJsRuntime*>(opaque);
            self.timed_out_ = self.timed_out_ || Clock::now() > self.deadline_;
            return self.timed_out_ ? 1 : 0;
        }

        // Called when a promise is rejected that nothing handles, and again if something handles it after all.
        void QuickJsRuntime::on_rejection(JSContext* context, JSValueConst promise, JSValueConst reason,
                                          bool is_handled, void* opaque) {
            auto& rejections = static_cast<QuickJsRuntime*>(opaque)->rejections_;
            if (is_handled) {
                std::erase_if(rejections, [&](const Rejection& rejection) {
                    return JS_VALUE_GET_PTR(rejection.promise.get()) == JS_VALUE_GET_PTR(promise);
                });
            } else {
                rejections.push_back({.promise = JsValue{context, JS_DupValue(context, promise)},
                                      .reason = JsValue{context, JS_DupValue(context, reason)}});
            }
        }

        void QuickJsRuntime::begin_call() {
            JS_UpdateStackTop(runtime_);  // the caller may be on another thread than last time
            timed_out_ = false;
            deadline_ = Clock::now() + config_.time_limit;
        }

        std::string QuickJsRuntime::take_error() {
            const bool timed_out = timed_out_;
            const std::string text = take_exception(context_);
            return timed_out ? std::format("stopped after {} ms: {}", config_.time_limit.count(), text) : text;
        }

        Result<void> QuickJsRuntime::load(const Guid& guid, std::string_view name, std::string_view code) {
            const std::string module_name{name};
            const auto failed = [&](std::string_view reason) {
                rejections_.clear();  // a module that throws also rejects its promise
                return make_error(ErrorCode::InvalidArgument, "{}: {}", name, reason);
            };
            modules_.erase(guid);
            std::erase_if(instances_, [&](const auto& item) { return item.second.script == guid; });

            begin_call();
            const std::string terminated{code};
            JsValue compiled{context_, JS_Eval(context_, terminated.c_str(), terminated.size(), module_name.c_str(),
                                               JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY)};
            if (compiled.is_exception()) {
                return failed(take_error());
            }
            // The context owns the module, so this stays valid after the evaluation.
            auto* module = static_cast<JSModuleDef*>(JS_VALUE_GET_PTR(compiled.get()));
            const JsValue evaluated{context_, JS_EvalFunction(context_, compiled.release())};
            if (evaluated.is_exception()) {
                return failed(take_error());
            }
            const JSPromiseStateEnum state = JS_PromiseState(context_, evaluated.get());
            if (state == JS_PROMISE_REJECTED) {
                const JsValue reason{context_, JS_PromiseResult(context_, evaluated.get())};
                return failed(describe(context_, reason.get()));
            }
            if (state == JS_PROMISE_PENDING) {
                return failed("await is not supported outside of functions");
            }

            const JsValue exports{context_, JS_GetModuleNamespace(context_, module)};
            if (exports.is_exception()) {
                return failed(take_error());
            }
            JsValue constructor{context_, JS_GetPropertyStr(context_, exports.get(), "default")};
            if (constructor.is_exception()) {
                return failed(take_error());
            }
            if (!JS_IsConstructor(context_, constructor.get())) {
                return failed("the default export must be a class");
            }
            modules_.insert_or_assign(guid, Module{.name = module_name, .constructor = std::move(constructor)});
            return {};
        }

        std::vector<std::string> QuickJsRuntime::update(World& world, f32 dt, const InputState& input) {
            std::vector<std::string> errors;
            if (stopped_) {
                return errors;
            }
            input_ = &input;
            world_ = &world;
            drop_stale_instances();
            // Listed first, because a script may change the world.
            std::vector<std::pair<Entity, Guid>> entities;
            world.each<scene::Script>([&](Entity entity, const scene::Script& script) {
                if (script.script.valid()) {
                    entities.emplace_back(entity, script.script);
                }
            });
            for (const auto& [entity, script] : entities) {
                Instance& instance =
                    instances_.try_emplace(pack(entity), Instance{.entity = entity, .script = script}).first->second;
                if (instance.failed) {
                    continue;
                }
                begin_call();
                if (const auto ok = update_instance(instance, dt); !ok) {
                    instance.failed = true;
                    instance.object = {};
                    errors.push_back(std::format("{}: {}", label(instance), ok.error().message));
                }
            }
            run_pending_jobs(errors);
            report_rejections(errors);
            input_ = nullptr;
            world_ = nullptr;
            return errors;
        }

        void QuickJsRuntime::drop_stale_instances() {
            std::erase_if(instances_, [&](const auto& item) {
                const auto* script = world_->get<scene::Script>(item.second.entity);
                return script == nullptr || script->script != item.second.script;
            });
        }

        Result<void> QuickJsRuntime::construct(Instance& instance) {
            const auto module = modules_.find(instance.script);
            if (module == modules_.end()) {
                return make_error(ErrorCode::NotFound, "the script is not loaded");
            }
            const JsValue entity{context_, new_entity(instance.entity)};
            std::array<JSValueConst, 1> args{entity.get()};
            JsValue object{context_, entity.is_exception()
                                         ? JS_EXCEPTION
                                         : JS_CallConstructor(context_, module->second.constructor.get(),
                                                              static_cast<int>(args.size()), args.data())};
            if (object.is_exception()) {
                return make_error(ErrorCode::Unknown, "{}", take_error());
            }
            instance.object = std::move(object);
            return {};
        }

        Result<void> QuickJsRuntime::update_instance(Instance& instance, f32 dt) {
            if (JS_IsUndefined(instance.object.get())) {
                if (auto ok = construct(instance); !ok) {
                    return ok;
                }
            }
            const JsValue function{context_, JS_GetPropertyStr(context_, instance.object.get(), "update")};
            if (function.is_exception()) {
                return make_error(ErrorCode::Unknown, "{}", take_error());
            }
            if (JS_IsUndefined(function.get())) {
                return {};
            }
            std::array<JSValueConst, 1> args{JS_NewFloat64(context_, static_cast<double>(dt))};
            const JsValue result{context_, JS_Call(context_, function.get(), instance.object.get(),
                                                   static_cast<int>(args.size()), args.data())};
            if (result.is_exception()) {
                return make_error(ErrorCode::Unknown, "{}", take_error());
            }
            if (JS_IsPromise(result.get())) {
                // Nothing waits for it, so its work and its errors would come at odd times.
                JS_PromiseMarkAsHandled(context_, result.get());
                std::erase_if(rejections_, [&](const Rejection& rejection) {
                    return JS_VALUE_GET_PTR(rejection.promise.get()) == JS_VALUE_GET_PTR(result.get());
                });
                return make_error(ErrorCode::Unsupported, "update must not be async");
            }
            return {};
        }

        std::string QuickJsRuntime::label(const Instance& instance) const {
            const auto module = modules_.find(instance.script);
            const auto* name = world_->get<scene::Name>(instance.entity);
            return std::format("{} on \"{}\"",
                               module != modules_.end() ? module->second.name : to_string(instance.script),
                               name != nullptr ? name->value : std::format("entity {}", instance.entity.index));
        }

        // Runs the callbacks of settled promises.
        void QuickJsRuntime::run_pending_jobs(std::vector<std::string>& errors) {
            begin_call();
            while (JS_IsJobPending(runtime_)) {
                JSContext* context = nullptr;
                const bool failed = JS_ExecutePendingJob(runtime_, &context) < 0;
                if (timed_out_ || Clock::now() > deadline_) {
                    // It is unknown which script is at fault, and the rest would hang every frame from now on.
                    stopped_ = true;
                    JS_FreeValue(context_, JS_GetException(context_));
                    errors.push_back(std::format("all scripts are stopped: promise callbacks took longer than {} ms",
                                                 config_.time_limit.count()));
                    return;
                }
                if (failed) {
                    errors.push_back(std::format("in a promise callback: {}", take_error()));
                }
            }
        }

        void QuickJsRuntime::report_rejections(std::vector<std::string>& errors) {
            constexpr std::size_t kMaxReported = 100;
            begin_call();  // describing a value can run a toString of the script
            const std::vector<Rejection> rejections = std::exchange(rejections_, {});
            for (const Rejection& rejection : rejections) {
                std::string text =
                    std::format("unhandled promise rejection: {}", describe(context_, rejection.reason.get()));
                // An update can reject the same way every frame.
                if (reported_rejections_.size() < kMaxReported && reported_rejections_.insert(text).second) {
                    errors.push_back(std::move(text));
                }
            }
        }

        JSValue QuickJsRuntime::new_entity(Entity entity) {
            const JSValue object = JS_NewObjectClass(context_, entity_class_);
            if (!JS_IsException(object)) {
                JS_SetOpaque(object, pack(entity));
            }
            return object;
        }

        std::optional<QuickJsRuntime::Target> QuickJsRuntime::target(JSValueConst self, int argc, JSValueConst* argv) {
            const void* opaque = JS_GetOpaque2(context_, self, entity_class_);
            if (opaque == nullptr) {
                return std::nullopt;  // JS_GetOpaque2 has thrown a TypeError
            }
            const Entity entity = unpack(opaque);
            const std::span<JSValueConst> args(argv, static_cast<std::size_t>(argc));
            const auto name = args.empty() ? std::string{"undefined"} : to_text(context_, args[0]);
            if (!name) {
                return std::nullopt;
            }
            if (world_ == nullptr) {
                throw_type_error(context_, "entities can only be used from a constructor or update");
                return std::nullopt;
            }
            if (!world_->alive(entity)) {
                throw_type_error(context_, "the entity no longer exists");
                return std::nullopt;
            }
            const scene::ComponentType* type = scene::find_component_type(*name);
            if (type == nullptr) {
                throw_type_error(context_, std::format("unknown component {}", *name));
                return std::nullopt;
            }
            return Target{.entity = entity, .type = type};
        }

        JSValue QuickJsRuntime::js_has(JSContext* context, JSValueConst self, int argc, JSValueConst* argv) {
            auto& runtime = from(context);
            const auto target = runtime.target(self, argc, argv);
            return target ? JS_NewBool(context, target->type->get(*runtime.world_, target->entity) != nullptr)
                          : JS_EXCEPTION;
        }

        JSValue QuickJsRuntime::js_get(JSContext* context, JSValueConst self, int argc, JSValueConst* argv) {
            auto& runtime = from(context);
            const auto target = runtime.target(self, argc, argv);
            if (!target) {
                return JS_EXCEPTION;
            }
            const void* component = target->type->get(*runtime.world_, target->entity);
            if (component == nullptr) {
                return JS_UNDEFINED;
            }
            JsValue object{context, JS_NewObject(context)};
            for (const FieldInfo& field : target->type->info->fields) {
                if (object.is_exception() || JS_SetPropertyStr(context, object.get(), field.name.c_str(),
                                                               to_js(context, get_field(component, field))) < 0) {
                    return JS_EXCEPTION;
                }
            }
            return object.release();
        }

        JSValue QuickJsRuntime::js_set(JSContext* context, JSValueConst self, int argc, JSValueConst* argv) {
            auto& runtime = from(context);
            const auto target = runtime.target(self, argc, argv);
            if (!target) {
                return JS_EXCEPTION;
            }
            const TypeInfo& info = *target->type->info;
            const std::span<JSValueConst> args(argv, static_cast<std::size_t>(argc));
            if (args.size() < 2 || !JS_IsObject(args[1])) {
                return throw_type_error(context, std::format("set needs an object with fields of {}", info.name));
            }
            JSPropertyEnum* names = nullptr;
            u32 count = 0;
            if (JS_GetOwnPropertyNames(context, &names, &count, args[1], JS_GPN_STRING_MASK | JS_GPN_ENUM_ONLY) < 0) {
                return JS_EXCEPTION;
            }
            // Everything is read before anything is written, so an error changes nothing.
            std::vector<std::pair<const FieldInfo*, FieldValue>> values;
            bool ok = true;
            for (const JSPropertyEnum& property : std::span(names, count)) {
                const JsValue key{context, JS_AtomToString(context, property.atom)};
                const std::string name = to_text(context, key.get()).value_or("");
                const FieldInfo* field = info.find_field(name);
                if (field == nullptr) {
                    throw_type_error(context, std::format("{} has no field {}", info.name, name));
                    ok = false;
                    break;
                }
                const JsValue value{context, JS_GetProperty(context, args[1], property.atom)};
                if (value.is_exception()) {
                    ok = false;
                    break;
                }
                if (JS_IsUndefined(value.get())) {
                    continue;  // what TypeScript allows for an optional property
                }
                auto converted =
                    from_js(context, field->kind, value.get(), std::format("{}.{}", info.name, field->name));
                if (!converted) {
                    ok = false;
                    break;
                }
                values.emplace_back(field, std::move(*converted));
            }
            JS_FreePropertyEnum(context, names, count);
            if (!ok) {
                return JS_EXCEPTION;
            }
            void* component = target->type->get(*runtime.world_, target->entity);
            if (component == nullptr) {
                return throw_type_error(context, std::format("the entity has no {}", info.name));
            }
            for (const auto& [field, value] : values) {
                set_field(component, *field, value);
            }
            return JS_UNDEFINED;
        }

        JSValue QuickJsRuntime::js_find_entity(JSContext* context, JSValueConst /*self*/, int argc,
                                               JSValueConst* argv) {
            auto& runtime = from(context);
            const std::span<JSValueConst> args(argv, static_cast<std::size_t>(argc));
            if (args.empty() || !JS_IsString(args[0])) {
                return throw_type_error(context, "findEntity needs a name");
            }
            const auto name = to_text(context, args[0]);
            if (!name) {
                return JS_EXCEPTION;
            }
            if (runtime.world_ == nullptr) {
                return throw_type_error(context, "findEntity can only be used from a constructor or update");
            }
            Entity found;
            runtime.world_->each<scene::Name>([&](Entity entity, const scene::Name& candidate) {
                if (!found.valid() && candidate.value == *name) {
                    found = entity;
                }
            });
            return found.valid() ? runtime.new_entity(found) : JS_UNDEFINED;
        }

        JSValue QuickJsRuntime::js_console(JSContext* context, JSValueConst /*self*/, int argc, JSValueConst* argv,
                                           int level) {
            std::string line = "[script]";
            for (const JSValueConst value : std::span(argv, static_cast<std::size_t>(argc))) {
                line += ' ';
                if (JS_IsError(value)) {
                    line += describe(context, value);
                    continue;
                }
                // Objects as JSON; what JSON cannot show (such as a function) as String() does.
                JsValue json;
                if (JS_IsObject(value)) {
                    json = JsValue{context, JS_JSONStringify(context, value, JS_UNDEFINED, JS_UNDEFINED)};
                    if (json.is_exception()) {
                        return JS_EXCEPTION;
                    }
                }
                const auto text = to_text(context, JS_IsUndefined(json.get()) ? value : json.get());
                if (!text) {
                    return JS_EXCEPTION;
                }
                line += *text;
            }
            Log::write(static_cast<LogLevel>(level), line);
            return JS_UNDEFINED;
        }
    }  // namespace

    Result<std::unique_ptr<ScriptRuntime>> create_script_runtime(const ScriptRuntimeConfig& config) {
        auto runtime = std::make_unique<QuickJsRuntime>(config);
        if (auto ok = runtime->init(); !ok) {
            return std::unexpected(std::move(ok.error()));
        }
        return runtime;
    }
}  // namespace ge::scripting
