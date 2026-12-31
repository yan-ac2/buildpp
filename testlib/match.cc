#include <cstddef>
#include <cstdio>
#include <string_view>
#include <string>
#include <type_traits>
#include <tuple>
#include <utility>

namespace detail {
    using namespace std;
    
    // template<typename T> 
    // using fwd_t = conditional_t<is_lvalue_reference_v<T>, T, T&&>;

    template <typename T, typename U>
    using const_ref_copy = std::conditional_t<
    is_const_v<T> || is_const_v<U>,
    const U,
    U
    >;
    template <typename T, typename U>
    using override_ref = std::conditional_t<
        is_rvalue_reference_v<T>,
        remove_reference_t<U>&&,
        U&
    >;
    template <typename T, typename U>
    using fwd_like_t = override_ref<remove_reference_t<T>,const_ref_copy<remove_reference_t<T>,remove_reference_t<U>>>;
    
    // template<typename T>
    // using move_t = remove_reference_t<T>&&;

    // template <size_t N>
    // StaticString(const char (&)[N]) -> StaticString<N>;
    inline constexpr unsigned int fnv1a_hash(const char* s, size_t len) noexcept {
        size_t hash = static_cast<size_t>(0x811c9dc5);
        const size_t prime = static_cast<size_t>(0x01000193);
        const char* const end {s + len};
        for (; s < end; ++s) {
            (hash ^= static_cast<size_t>(*s)) *= prime;
        }
        return hash;
    }
    static_assert(fnv1a_hash("foobar",6) == 0xbf9cf968, "foobar 32-bit mismatch");

    struct StaticLabel {
        const unsigned int hash{0};
        
        template <size_t N>
        constexpr StaticLabel(const char (&s)[N]) noexcept 
        : hash(fnv1a_hash(s, N)) 
        {}
        template <size_t N>
        constexpr StaticLabel(const StaticLabel& s) noexcept 
        : hash(s.hash) 
        {}

        // 2. Integer Constructor (stores int value and hashes the int)
        constexpr StaticLabel(int val) noexcept 
        : hash(itoHash(val))
        {}
        
        constexpr StaticLabel() = default;
        constexpr auto itoHash(int val) noexcept -> unsigned int {
            unsigned int ret;
            char digits[24];
            int len = 0;
            int temp = val < 0 ? -val : val;

            do {
                digits[len++] = static_cast<char>('0' + (temp % 10));
                temp /= 10;
            } while (temp > 0);

            if (val < 0) digits[len++] = '-';

            char buf[24]{};
            for (int i = 0; i < len; ++i) {
                buf[i] = digits[len - 1 - i];
            }
            return ret = fnv1a_hash(buf,static_cast<size_t>(len));
        }
        constexpr auto slen(const char* s) noexcept -> unsigned int {
            size_t ret{0};
            while (*s != '\0') {
                ++ret;
            }
            return ret;
        }
        
        constexpr bool operator==(const StaticLabel& other) const noexcept {  
            return hash == other.hash;
        }
        
        constexpr bool operator==(const unsigned int& other) const noexcept {  
            return hash == other;
        }

    };

    template<typename T>
    inline constexpr size_t pack_size_v = 0;
    template <template <typename...> class Container, typename... Ts>
    inline constexpr std::size_t pack_size_v<Container<Ts...>> = sizeof...(Ts);
    template <template <typename T, T...> class Container, typename T, T... Vs>
    inline constexpr std::size_t pack_size_v<Container<T, Vs...>> = sizeof...(Vs);
    
    namespace tuple_util {

        // Equivalent operator version
        template <size_t... Is1, size_t... Is2>
        inline constexpr auto operator+(index_sequence<Is1...>&&, index_sequence<Is2...>&&) {
            return index_sequence<Is1..., Is2...>{};
        }
        
        // 1. Count how many times TargetType appeared in TupleA BEFORE position UpToIdx
        template <typename TargetType, typename TupleA, size_t UpToIdx>
        inline constexpr size_t count_previous_occurrences {
            []<size_t... Is>(index_sequence<Is...>) {
                return ((is_same_v<
                    TargetType,
                    remove_cvref_t<tuple_element_t<Is, TupleA>>
                > ? 1 : 0) + ... + 0);
            }(make_index_sequence<UpToIdx>{})
        };

        template <typename TargetType, typename Tuple,size_t TargetOccurrence, size_t CurrentIdx = 0>
        inline constexpr size_t find_matching_context_index {[]{
            constexpr size_t TupleSize = tuple_size_v<Tuple>;
            
            if constexpr (CurrentIdx >= TupleSize) {
                return static_cast<size_t>(-1);
            } 
            else {
                using ElementType = remove_cvref_t<tuple_element_t<CurrentIdx, Tuple>>;
                
                if constexpr (is_same_v<TargetType, ElementType>) {
                    // if constexpr (FoundCount == TargetOccurrence) {
                        return CurrentIdx; // FOUND MATCH
                    // } else {
                    //     return find_matching_context_index<
                    //         TargetType, Tuple, TargetOccurrence, CurrentIdx + 1>();
                    // }
                } else {
                    return find_matching_context_index<TargetType, Tuple, TargetOccurrence, CurrentIdx + 1>();
                }
            }
        }()};
        template <typename TargetType, typename Tuple, size_t TargetOccurrence,size_t CurrentIdx = 0, size_t FoundCount = 0>
        inline constexpr size_t find_nth_matching_context_index { []{
            constexpr size_t TupleSize = tuple_size_v<Tuple>;
            
            if constexpr (CurrentIdx >= TupleSize) {
                return static_cast<size_t>(-1);
            } 
            else {
                using ElementType = remove_cvref_t<tuple_element_t<CurrentIdx, Tuple>>;
                
                if constexpr (is_same_v<TargetType, ElementType>) {
                    if constexpr (FoundCount == TargetOccurrence) {
                        return CurrentIdx;
                    } else {
                        return find_nth_matching_context_index<TargetType, Tuple, TargetOccurrence, CurrentIdx + 1, FoundCount + 1>;
                    }
                } else {
                    return find_nth_matching_context_index<TargetType, Tuple, TargetOccurrence, CurrentIdx + 1, FoundCount>;
                }
            }
        }()};

        template <typename TupleA, typename TupleB>
        inline constexpr auto cross_index_type{ []{
            constexpr size_t SizeA = tuple_size_v<TupleA>;

            return []<size_t... IsA>(index_sequence<IsA...>) {
                
                auto map_parameter = []<size_t IdxA>() {
                    using CleanTypeA = remove_cvref_t<tuple_element_t<IdxA, TupleA>>;
                    
                    constexpr size_t Occurrence = count_previous_occurrences<CleanTypeA, TupleA, IdxA>;
                    constexpr size_t MatchedIdxB = find_nth_matching_context_index<CleanTypeA, TupleB, Occurrence>;

                    return conditional_t<
                    MatchedIdxB != static_cast<size_t>(-1), 
                    index_sequence<MatchedIdxB>, 
                    index_sequence<>>{};
                };

                return (map_parameter.template operator()<IsA>() + ... + index_sequence<>{});

            }(make_index_sequence<SizeA>{});
        }()};
        template <typename T, T Value>
        inline constexpr T compiletime {Value};
        template <size_t Val,typename T, T... Filter>
        inline constexpr bool is_in_sequence {((Val == Filter) || ...)};
        
        template <typename T,typename T2>
        inline constexpr decltype(auto) filter_sequence {T{}};
        template <size_t... Vs,size_t... Filter>
        inline constexpr decltype(auto) filter_sequence<index_sequence<Vs...>,index_sequence<Filter...>> {
            (conditional_t<is_in_sequence<Vs,size_t,Filter...>,
                index_sequence<>,
                index_sequence<Vs>
            >{} + ... + index_sequence<>{})
        };
        
        // template<typename Is,size_t... Filter>
        // inline constexpr decltype(auto) remove_from_index = Is{};
        template<size_t... Filter,size_t... Vs>
        inline constexpr auto remove_from_index(index_sequence<Vs...>) {return filter_sequence<index_sequence<Vs...>,index_sequence<Filter...>>;}

        template<typename Tuple,typename Is,auto... I>
        inline constexpr decltype(auto) get_types2 = Tuple{};
        template <typename Tuple,size_t... Filter>
        inline constexpr decltype(auto) get_types2<Tuple,index_sequence<Filter...>> {
            tuple<tuple_element_t<Filter, Tuple>...>{}
        };
        template <typename Tuple,size_t... Filter>
        inline constexpr decltype(auto) get_types2<Tuple,size_t,Filter...> {
            tuple<tuple_element_t<Filter, Tuple>...>{}
        };
    }
    template<typename Tuple,typename Is>
    using type_from_sequence = decltype(tuple_util::get_types2<Tuple,Is>); 
    
    template<typename Tuple,size_t... V>
    using type_from_index = decltype(tuple_util::get_types2<Tuple,size_t,V...>); 
     
    template<typename Is,size_t... Filter>
    using remove_from_sequence = decltype(tuple_util::remove_from_index<Filter...>(Is{})); 
    
    template<typename Tuple,size_t... V>
    using type_from_index_invert = remove_const_t<decltype(tuple_util::get_types2<Tuple,remove_from_sequence<decltype(make_index_sequence<pack_size_v<Tuple>>{}), V...>>)>; 
    
    using testt = tuple<int,char,float>; 
    static_assert(is_same_v<type_from_index_invert<testt,0,2>, tuple<char>>);
    static_assert(is_same_v<remove_from_sequence<index_sequence<1,2,3>, 2>, index_sequence<1,3>>);
    template <typename TupleA, typename TupleB>
    using get_indices_from_t = remove_cvref_t<decltype(tuple_util::cross_index_type<TupleA, TupleB>)>;
    
    template <typename TupleA, typename TupleB>
    constexpr auto count_total_matches_t = pack_size_v<get_indices_from_t<TupleA, TupleB>>;
    
    template <typename TupleA, typename TupleB>
    constexpr bool is_one_matching_index_t = (count_total_matches_t<TupleA, TupleB> == 1);

    template <auto Accessor, auto Value, typename Tuple,typename Is = void,size_t... Idx>
    inline constexpr size_t find_index { static_cast<size_t>(-1) };
    template <auto Accessor, auto Value, typename Tuple,size_t... I>
    inline constexpr size_t find_index<Accessor,Value,Tuple,index_sequence<I...>> { 
        []{
            using CleanTuple = remove_cvref_t<Tuple>;
            size_t found_index = tuple_size_v<CleanTuple>;
            auto getWithLabel = [&]<size_t Idx>(){
                using element = remove_cvref_t<tuple_element_t<Idx, CleanTuple>>;
                if constexpr ( requires (element tt) { tt.label;}) {
                    if (Accessor.template operator()<element>() == Value) {
                        found_index = Idx;
                        return true;
                    } else {
                        return false;
                    }
                } else {
                    return false;
                }
            };
            (getWithLabel.template operator()<I>() || ...);
            return found_index;
        }()
    };

    template <auto Accessor, auto Value, typename Tuple>
    inline constexpr size_t find_index_v =  find_index<Accessor,Value,remove_cvref_t<Tuple>,make_index_sequence<tuple_size_v<Tuple>>>;

    template <auto Accessor,typename T,typename CasesTuple, size_t... Is>
    inline constexpr size_t find_by_value(T target_hash, index_sequence<Is...>) {
        using CleanTuple = remove_cvref_t<CasesTuple>;
        size_t found_index = static_cast<size_t>(-1);
        auto getWithLabel = [&]<size_t Idx>(){
            using element = remove_cvref_t<tuple_element_t<Idx, CleanTuple>>;
            if constexpr ( requires (element tt) { tt.label;}) {
                if (Accessor.template operator()<element>() == target_hash) {
                    found_index = Idx;
                    return true;
                } else {
                    return false;
                }
            } else {
                return false;
            }
        };
        (getWithLabel.template operator()<Is>() || ...);
        return found_index;
    }
    
    template<typename Fn,class Class,typename Tuple ,size_t... I>
    inline constexpr decltype(auto) apply_index (const Fn& fn,const Class& c,Tuple& t,index_sequence<I...>) 
    noexcept(noexcept((c.*fn)(get<I>(t)...))) 
    {
        return (c.*fn)(get<I>(t)...);
    }
    template<typename Fn,typename... F,typename Tuple ,size_t... I> requires ((!(is_class_v<F> && !is_member_function_pointer_v<Fn>) &&...))
    inline constexpr decltype(auto) apply_index (Fn&& fn,F&&... first,Tuple& t,index_sequence<I...>) 
    noexcept(noexcept(forward<Fn>>(fn)(forward(first)...,get<I>(t)...))) 
    {
        return forward<Fn>(fn)(forward<F>(first)...,get<I>(t)...);
    }
    template<typename Fn,typename Tuple ,size_t... I>
    inline constexpr decltype(auto) apply_index (Fn&& fn,Tuple& t,index_sequence<I...>) 
    noexcept(noexcept(forward<Fn>(fn)(get<I>(t)...))) 
    {
        return forward<Fn>(fn)(get<I>(t)...);
    }

    // Base helper for non-member argument traits
    template <typename Ret, typename... Args>
    struct function_traits_base {
        using return_type     = Ret;
        using args_tuple      = tuple<Args...>;
        using args_tuple_temp = tuple<decay_t<Args>...>; // Value types to prevent dangling refs
        using args_tuple_ptr  = tuple<add_pointer_t<decay_t<Args>>...>;
        using Idx_seq         = make_index_sequence<sizeof...(Args)>;

        static constexpr size_t argc = sizeof...(Args);

        template <size_t N>
        using arg_type = tuple_element_t<N, args_tuple>;
    };

    // 1. Correct Primary Template (Single parameter T)
    template <typename T, typename = void>
    struct function_traits : function_traits_base<T> {
        static constexpr bool is_function          = false;
        static constexpr bool is_member_function   = false;
        static constexpr bool is_noexcept          = false;
    };
    #define DEFINE_FUNCTION_TRAITS(ACCESSOR,QUALIFIERS,NOEXCEPT_VAL) \
    template <typename Ret, typename... Args>                \
    struct function_traits<Ret ACCESSOR (Args...) QUALIFIERS>\
    : function_traits_base<Ret, Args...> {                   \
        using fn_type = Ret ACCESSOR (Args...) QUALIFIERS ;  \
        static constexpr bool is_function         = true;        \
        static constexpr bool is_member_function  = false;       \
        static constexpr bool is_noexcept         = NOEXCEPT_VAL;\
    };                                                       
    DEFINE_FUNCTION_TRAITS(,,false)
    DEFINE_FUNCTION_TRAITS(,volatile,false)
    DEFINE_FUNCTION_TRAITS(,noexcept,true)
    // DEFINE_FUNCTION_TRAITS(,noexcept volatile,true)

    DEFINE_FUNCTION_TRAITS((*),,false)
    DEFINE_FUNCTION_TRAITS((*),noexcept,true)

    DEFINE_FUNCTION_TRAITS((&),,false)
    DEFINE_FUNCTION_TRAITS((&),noexcept,true)

    #undef DEFINE_FUNCTION_TRAITS
    #undef EMPTY

    // Macro helper to generate member function pointer specializations cleanly
    #define DEFINE_MEMBER_FUNCTION_TRAITS(QUALIFIERS, NOEXCEPT_VAL)                         \
    template <typename Ret, typename Class, typename... Args>                               \
    struct function_traits<Ret (Class::*)(Args...) QUALIFIERS>                              \
        : function_traits_base<Ret, Args...> {                                              \
        using class_type = Class;                                                           \
        using fn_type    = Ret (Class::*)(Args...) QUALIFIERS;                              \
        using args_tuple_class_temp = tuple<Class*, decay_t<Args>...>;                      \
        static constexpr bool is_function        = false;                                   \
        static constexpr bool is_member_function = true;                                    \
        static constexpr bool is_noexcept        = NOEXCEPT_VAL;                            \
    };

    // Generate for standard combinations of const / volatile / ref / noexcept
    DEFINE_MEMBER_FUNCTION_TRAITS(, false)
    DEFINE_MEMBER_FUNCTION_TRAITS(const, false)
    DEFINE_MEMBER_FUNCTION_TRAITS(volatile, false)
    DEFINE_MEMBER_FUNCTION_TRAITS(const volatile, false)
    DEFINE_MEMBER_FUNCTION_TRAITS(&, false)
    DEFINE_MEMBER_FUNCTION_TRAITS(const &, false)
    DEFINE_MEMBER_FUNCTION_TRAITS(&&, false)

    DEFINE_MEMBER_FUNCTION_TRAITS(noexcept, true)
    DEFINE_MEMBER_FUNCTION_TRAITS(const noexcept, true)
    DEFINE_MEMBER_FUNCTION_TRAITS(volatile noexcept, true)
    DEFINE_MEMBER_FUNCTION_TRAITS(const volatile noexcept, true)
    DEFINE_MEMBER_FUNCTION_TRAITS(& noexcept, true)
    DEFINE_MEMBER_FUNCTION_TRAITS(const & noexcept, true)
    DEFINE_MEMBER_FUNCTION_TRAITS(&& noexcept, true)

    #undef DEFINE_MEMBER_FUNCTION_TRAITS

    template <typename T, typename = void>
    struct function_traits_util {
        using type = function_traits<T>;
    };

    template <typename T>
    struct function_traits_util<T, void_t<decltype(&remove_cvref_t<T>::operator())>> {
        using type = typename function_traits_util<decltype(&remove_cvref_t<T>::operator())>::type;
    };

    template <typename T>
    using function_traits_t = typename function_traits_util<remove_cvref_t<T>>::type;

    // template <typename T>
    // struct get_ref {
    //     using type = std::conditional_t<std::is_scalar_v<T>,const T,const T&>;
    // };

    // template <>
    // struct get_ref<void> {
    //     using type = void;
    // };

    // template <typename T>
    // struct get_ref<T&> {
    //     using type = std::conditional_t<std::is_scalar_v<T>,const T,const T&>;
    // };
    // template <typename T>
    // struct get_ref<T&&> {
    //     using type = const T&&;
    // };
    // template <typename T> requires (!is_lvalue_reference_v<remove_reference_t<T>>)
    // struct get_ref<T> {
    //     using type = const T;
    // };


    // template<typename T>
    // using get_ref_t = typename get_ref<T>::type;

    enum class FlowKind : int {
        Terminal,   
        Fallthrough, 
        Goto,
        Composite,
    };


    struct DefaultState {};
    struct Wildcard {};
    // template<>
    // struct get_ref<DefaultState> {
    //     using type = DefaultState;
    // };
    template<typename T>
    struct TypePred {
        using type = T;
    };


    template <typename T>
    inline constexpr bool is_type_pred = false_type{};

    template <typename T>
    inline constexpr bool is_type_pred<TypePred<T>> = true_type{};

    template <FlowKind Kind>
    struct SignalBase {
        static constexpr FlowKind static_flow_kind = Kind;
    };

    // 1. Fallthrough signals
    struct fallthrough_t : SignalBase<FlowKind::Fallthrough> {};

    // 2. Dynamic Hash Goto
    struct goto_hash_t : SignalBase<FlowKind::Goto> { 
        const StaticLabel label {0}; 

        constexpr goto_hash_t() = default;
        constexpr explicit goto_hash_t(StaticLabel h) noexcept : label(h) {}
    };

    // 3. Static Label Goto (adds compile-time label metadata directly)
    template <StaticLabel LabelID>
    struct goto_case_t : SignalBase<FlowKind::Goto> {
        static constexpr bool is_static_label = true;
        static constexpr auto label = LabelID;
    };


    inline constexpr fallthrough_t fallthrough = fallthrough_t{};
    
    enum class OperationType { None, eq, neq, lt, lte, gt, gte, unary, Closed, Open, HalfOpenLeft, HalfOpenRight, Or, ClosedOr , HalfOpenOrLeft, HalfOpenOrRight, And };
    template <OperationType iType, typename T> 
    requires (is_arithmetic_v<T> || is_same_v<T, bool> || is_same_v<T, DefaultState>)
    struct Interval_t;

    namespace concepts {
        template <typename T>
        inline constexpr bool is_range_inst = false_type{};
        
        template <OperationType iType,typename T>
        inline constexpr bool is_range_inst<Interval_t<iType,T>> = true_type{};
        
        template <typename T>
        concept is_range_instance = is_range_inst<remove_cvref_t<T>>;
    }
    
    template <OperationType Op, concepts::is_range_instance Range1,concepts::is_range_instance Range2>
    struct IntervalCompound;
    template <OperationType iType = OperationType::None, typename T = DefaultState> 
    requires (is_arithmetic_v<T> || is_same_v<T, bool> || is_same_v<T, DefaultState>)
    struct Interval_t {
        using enum OperationType;
        using this_type = Interval_t<iType,T>;
        static constexpr auto op = iType;
        static constexpr auto arr_size = op > unary ? 2 : 1;
        using storage_t = T[arr_size];
        storage_t data;
        constexpr Interval_t(this_type&& other) noexcept requires (op < unary) : data(other.data[0]) {}
        constexpr Interval_t(const this_type& other) noexcept requires (op < unary) : data{other.data[0]} {}
        constexpr Interval_t(this_type&& other) noexcept requires (op > unary) : data{other.data[0],other.data[1]} {}
        constexpr Interval_t(const this_type& other) noexcept requires (op > unary) : data{other.data[0],other.data[1]} {}
        
        constexpr Interval_t() noexcept : data{} {}
        constexpr Interval_t(T val) noexcept requires (op < unary) : data{val} {}
        constexpr Interval_t(T lhs, T rhs) noexcept requires (op > unary) : data{lhs, rhs} {}

        template<typename Target>
        constexpr bool contains(Target target) const noexcept {
            if constexpr (op == None) {
                return false;
            } else 
            if constexpr (op == eq) {
                return target == data[0];
            } else 
            if constexpr (op == neq) {
                return target != data[0];
            } else 
            if constexpr (op == lt) {
                return target < data[0];
            } else 
            if constexpr (op == lte) {
                return target <= data[0];
            } else 
            if constexpr (op == gt) {
                return target > data[0];
            } else 
            if constexpr (op == gte) {
                return target >= data[0];
            } else 
            if constexpr (op == Closed) {
                return (target >= data[0]) && (target <= data[1]);
            } else 
            if constexpr (op == Open) {
                return (target > data[0]) && (target < data[1]);
            } else 
            if constexpr (op == HalfOpenRight) { // (min, max]
                return (target > data[0]) && (target <= data[1]);
            } else 
            if constexpr (op == HalfOpenLeft) { // [min, max)
                return (target >= data[0]) && (target < data[1]);
            } else 
            if constexpr (op == Or) { // Outside (min, max)
                return (target < data[0]) || (target > data[1]);
            } else 
            if constexpr (op == HalfOpenOrLeft) { // Outside (min, max)
                return (target <= data[0]) || (target > data[1]);
            } else 
            if constexpr (op == HalfOpenOrRight) { // Outside (min, max)
                return (target < data[0]) || (target >= data[1]);
            } else 
            if constexpr (op == ClosedOr) { // Outside (min, max)
                return (target <= data[0]) || (target >= data[1]);
            } 
            else {
                return false;
            }
        }

        // Friend operators for initial left-hand bounds (e.g., 1 < x)
        template<typename R> requires (is_arithmetic_v<R>)
        friend consteval auto operator <(R lhs,const this_type&) noexcept -> Interval_t<gt, R> {
            return Interval_t<gt, R>(lhs);
        }
        template<typename R> requires (is_arithmetic_v<R>)
        friend consteval auto operator <=(R lhs,const this_type&) noexcept -> Interval_t<gte, R> {
            return Interval_t<gte, R>(lhs);
        }
        template<typename R> requires (is_arithmetic_v<R>)
        friend consteval auto operator >(R lhs,const this_type&) noexcept -> Interval_t<lt, R> {
            return Interval_t<lt, R>(lhs);
        }
        template<typename R> requires (is_arithmetic_v<R>)
        friend consteval auto operator >=(R lhs,const this_type&) noexcept -> Interval_t<lte, R> {
            return Interval_t<lte, R>(lhs);
        }
        template<typename R> requires (is_arithmetic_v<R>)
        friend consteval auto operator ==(R lhs,const this_type&) noexcept -> Interval_t<eq, R> {
            return Interval_t<eq, R>(lhs);
        }
        template<typename R> requires (is_arithmetic_v<R>)
        friend consteval auto operator !=(R lhs,const this_type&) noexcept -> Interval_t<neq, R> {
            return Interval_t<neq, R>(lhs);
        }

        // Member operators for chaining ranges (e.g., 1 < x < 5)
        template<typename R> requires (is_arithmetic_v<R>)
        consteval auto operator <(R rhs) const noexcept {
            if constexpr (op == None) {
                return Interval_t<lt, R>(rhs);
            } 
            else if constexpr (op == gt) {
                return Interval_t<Open, T>(data[0], rhs);
            }
            else if constexpr (op == gte) {
                return Interval_t<HalfOpenLeft, T>(data[0], rhs);
            }
            else if constexpr(op == lt) {
                return Interval_t<Or, T>(data[0], rhs);
            }
            else if constexpr(op == lte) {
                return Interval_t<HalfOpenOrLeft, T>(data[0], rhs);
            }
        }
        
        template<typename R> requires (is_arithmetic_v<R>)
        consteval auto operator <=(R rhs) const noexcept {
            if constexpr (op == None) {
                return Interval_t<lte, R>(rhs);
            }
            else if constexpr (op == gte) {
                return Interval_t<Closed, T>(data[0], rhs);
            }
            else if constexpr (op == gt) {
                return Interval_t<HalfOpenRight, T>(data[0], rhs);
            }
            else if constexpr (op == lt) {
                return Interval_t<HalfOpenOrRight, T>(data[0], rhs);
            }
            else if constexpr (op == lte) {
                return Interval_t<ClosedOr, T>(data[0], rhs);
            }
        }
        template<typename R> requires (is_arithmetic_v<R>)
        consteval auto operator >(R rhs) const noexcept {
            if constexpr (op == None) {
                return Interval_t<gt, R>(rhs);
            }
        }
        
        template<typename R> requires (is_arithmetic_v<R>)
        consteval auto operator >=(R rhs) const noexcept {
            if constexpr (op == None) {
                return Interval_t<gte, R>(rhs);
            }
        }
        template<typename Rhs> requires concepts::is_range_instance<Rhs>
        consteval auto operator ||(Rhs&& rhs) noexcept {
            return IntervalCompound<Or,this_type,remove_cvref_t<Rhs>>{detail::move(*this),detail::move(rhs)};
        }
        template<typename Rhs> requires concepts::is_range_instance<Rhs>
        consteval auto operator &&(Rhs&& rhs) noexcept {
            return IntervalCompound<And,this_type,remove_cvref_t<Rhs>>{detail::move(*this),detail::move(rhs)};
        }
        
        template<typename R>
        constexpr auto operator ==(R rhs) const noexcept {
            if constexpr (op == None) {
                return Interval_t<eq, R>(rhs);
            } else {
                return contains(rhs);
            }
        }
        
        template<typename R>
        constexpr auto operator !=(R rhs) const noexcept {
            if constexpr (op == None) {
                return Interval_t<neq, R>(rhs);
            } else {
                return !contains(rhs);
            }
        }
    };

    template <OperationType Op, concepts::is_range_instance Range1,concepts::is_range_instance Range2>
    struct IntervalCompound {
        Range1 lhs;
        Range2 rhs;
        
        constexpr IntervalCompound(Range1&& l,Range2&& r) 
        : lhs(detail::forward<Range1>(l)) ,rhs(detail::forward<Range2>(r)) {}

        template <typename Target>
        constexpr bool contains(Target target) const noexcept {
            if constexpr (Op == OperationType::Or) {
                return lhs.contains(target) || rhs.contains(target);
            } else {
                return lhs.contains(target) && rhs.contains(target);
            }
        }

        template <typename Target>
        constexpr bool operator == (Target target) {
            return contains(target);
        }
        static_assert(Op == OperationType::Or || Op == OperationType::And, "Requires RangeType And / Or");
    };

    template <OperationType Op = OperationType::Or,typename Range1,typename Range2>
    IntervalCompound(Range1,Range2) -> IntervalCompound<Op,Range1,Range2>;

    
    namespace concepts {
        template <typename T>
        concept IsSignal = requires { T::static_flow_kind; };
        
        template <typename T>
        concept IsGotoSignal = derived_from<decay_t<T>, SignalBase<FlowKind::Goto>>;
        template <typename T>
        concept IsFallthroughSignal = derived_from<decay_t<T>, SignalBase<FlowKind::Fallthrough>>;
        template <typename T>
        concept IsStaticGotoSignal = IsGotoSignal<T> and requires {
            requires decay_t<T>::is_static_label;
        };
        
        template <typename T>
        concept IsDynamicGotoSignal = IsGotoSignal<T> and !IsStaticGotoSignal<T>;
        
        template <typename T>
        concept isTypePred = is_type_pred<T>;
        template <typename T,typename R>
        concept ContainsPred = requires (T r,R v) {
            {r.contains(v)} -> convertible_to<bool>;
        };

    }
    template <typename retTuple,size_t diff,size_t... I,typename...T,size_t... Idx>
    constexpr retTuple unordered_tuple(index_sequence<I...>,index_sequence<Idx...>,auto&& c,T&&... args) {
        retTuple temp;
        ((get<Idx>(temp) = detail::forward<T>(args)),...);
        ((get<I>(temp) = detail::forward<decltype(get<I - diff>(c)),tuple_element_t<I - diff, remove_cvref_t<decltype(c)> >>(get<I - diff>(c))),...);
        return temp;
    }
    template <auto Fn,size_t... I> 
    struct bind_fn{
        using Traits = function_traits_t<decltype(Fn)>; 
        using TempTuple = typename Traits::args_tuple_temp;
        using FilterTuple = type_from_index_invert<TempTuple,I...>;
        template<size_t Idx>
        using Args_t = tuple_element_t<Idx, TempTuple>;
        using index = remove_from_sequence<make_index_sequence<Traits::argc>, I...>;
        static constexpr bool has_args {Traits::argc > 0};
        using TempArgs = conditional_t<has_args,tuple<Args_t<I>...>, Wildcard>;
        static constexpr size_t diff {Traits::argc - sizeof...(I)};
        template<size_t Idx>
        static constexpr size_t get_idx {Idx > 1 ? Idx - diff : 0};
        
        const TempArgs c{};
        
        template<typename... T>
        constexpr Traits::return_type invoke(T&&... args) noexcept {
            if constexpr(is_same_v<tuple<decay_t<T>...>, TempTuple>) {
                return (Fn)(detail::forward<T>(args)...);
            } else
            if constexpr(is_same_v<tuple<decay_t<T>...,Args_t<I>...>, TempTuple>) {
                return (Fn)(detail::forward<T>(args)...,get<get_idx<I>>(c)...);
            } else 
            if constexpr(is_same_v<tuple<Args_t<I>...,decay_t<T>...>, TempTuple>) {
                return (Fn)(get<get_idx<I>>(c)...,detail::forward<T>(args)...);
            } else 
            if constexpr(is_same_v<tuple<Args_t<I>...>, TempTuple>) {
                return (Fn)(get<get_idx<I>>(c)...);
            } else 
            {
                return [temp = unordered_tuple<TempTuple,diff>(index_sequence<I...>{},index{},c,detail::forward<T>(args)...)]<size_t... Id>(index_sequence<Id...>){
                    return (Fn)(get<Id>(temp)...);
                }(make_index_sequence<Traits::argc>{});
            }
                __builtin_unreachable();
        }
        template<typename... T>
        constexpr Traits::return_type invoke(T&&... args) const noexcept {
            if constexpr(is_same_v<tuple<decay_t<T>...>, TempTuple>) {
                return (Fn)(detail::forward<T>(args)...);
            } else
            if constexpr(is_same_v<tuple<decay_t<T>...,Args_t<I>...>, TempTuple>) {
                return (Fn)(detail::forward<T>(args)...,get<get_idx<I>>(c)...);
            } else 
            if constexpr(is_same_v<tuple<Args_t<I>...,decay_t<T>...>, TempTuple>) {
                return (Fn)(get<get_idx<I>>(c)...,detail::forward<T>(args)...);
            } else 
            if constexpr(is_same_v<tuple<Args_t<I>...>, TempTuple>) {
                return (Fn)(get<get_idx<I>>(c)...);
            } else 
            {
                return [temp = unordered_tuple<TempTuple,diff>(index_sequence<I...>{},index{},c,detail::forward<T>(args)...)]<size_t... Id>(index_sequence<Id...>){
                    return (Fn)(get<Id>(temp)...);
                }(make_index_sequence<Traits::argc>{});
            }
                __builtin_unreachable();
        }
        
        template<typename... T>
        constexpr Traits::return_type operator()(T&&... args) noexcept {
            return invoke(detail::forward<T>(args)...);
        }
        template<typename... T>
        constexpr Traits::return_type operator()(T&&... args) const noexcept {
            return invoke(detail::forward<T>(args)...);
        }
    };
    template <auto Fn,size_t... I> requires (function_traits_t<decltype(Fn)>::is_member_function && !is_class_v<decltype(Fn)>) 
    struct bind_fn<Fn,I...>{
        using Traits = function_traits_t<decltype(Fn)>; 
        using TempTuple = typename Traits::args_tuple_temp;
        using FilterTuple = type_from_index_invert<TempTuple,I...>;
        template<size_t Idx>
        using Args_t = tuple_element_t<Idx, TempTuple>;
        using index = remove_from_sequence<make_index_sequence<Traits::argc>, I...>;
        static constexpr bool has_args {Traits::argc > 0};
        using TempArgs = conditional_t<has_args,tuple<Args_t<I>...>, Wildcard>;
        static constexpr size_t diff {Traits::argc - sizeof...(I)};
        template<size_t Idx>
        static constexpr size_t get_idx {Idx > 1 ? Idx - diff : 0};
        
        const TempArgs c{};
        
        template<typename... T>
        constexpr Traits::return_type invoke(const Traits::class_type& ins,T&&... args) noexcept {
            if constexpr(is_same_v<tuple<decay_t<T>...>, TempTuple>) {
                return (ins.*Fn)(detail::forward<T>(args)...);
            } else
            if constexpr(is_same_v<tuple<decay_t<T>...,Args_t<I>...>, TempTuple>) {
                return (ins.*Fn)(detail::forward<T>(args)...,get<get_idx<I>>(c)...);
            } else 
            if constexpr(is_same_v<tuple<Args_t<I>...,decay_t<T>...>, TempTuple>) {
                return (ins.*Fn)(get<get_idx<I>>(c)...,detail::forward<T>(args)...);
            } else 
            if constexpr(is_same_v<tuple<Args_t<I>...>, TempTuple>) {
                return (ins.*Fn)(get<get_idx<I>>(c)...);
            } else 
            {
                return [&ins,temp = unordered_tuple<TempTuple,diff>(index_sequence<I...>{},index{},c,detail::forward<T>(args)...)]<size_t... Id>(index_sequence<Id...>){
                    return (ins.*Fn)(get<Id>(temp)...);
                }(make_index_sequence<Traits::argc>{});
            }
                __builtin_unreachable();
        }
        template<typename... T>
        constexpr Traits::return_type invoke(const Traits::class_type& ins,T&&... args) const noexcept {
            if constexpr(is_same_v<tuple<decay_t<T>...>, TempTuple>) {
                return (ins.*Fn)(detail::forward<T>(args)...);
            } else
            if constexpr(is_same_v<tuple<decay_t<T>...,Args_t<I>...>, TempTuple>) {
                return (ins.*Fn)(detail::forward<T>(args)...,get<get_idx<I>>(c)...);
            } else 
            if constexpr(is_same_v<tuple<Args_t<I>...,decay_t<T>...>, TempTuple>) {
                return (ins.*Fn)(get<get_idx<I>>(c)...,detail::forward<T>(args)...);
            } else 
            if constexpr(is_same_v<tuple<Args_t<I>...>, TempTuple>) {
                return (ins.*Fn)(get<get_idx<I>>(c)...);
            } else 
            {
                return [&ins,temp = unordered_tuple<TempTuple,diff>(index_sequence<I...>{},index{},c,detail::forward<T>(args)...)]<size_t... Id>(index_sequence<Id...>){
                    return (ins.*Fn)(get<Id>(temp)...);
                }(make_index_sequence<Traits::argc>{});
            }
                __builtin_unreachable();
        }
        
        template<typename... T>
        constexpr Traits::return_type operator()(const Traits::class_type& ins,T&&... args) noexcept {
            return invoke(ins,detail::forward<T>(args)...);
        }
        template<typename... T>
        constexpr Traits::return_type operator()(const Traits::class_type& ins,T&&... args) const noexcept {
            return invoke(ins,detail::forward<T>(args)...);
        }
    };
    template <auto Fn> 
    struct bind_fn<Fn>{
        using Traits = function_traits_t<decltype(Fn)>; 
        using TempTuple = typename Traits::args_tuple_temp;
        static constexpr bool has_args {Traits::argc > 0};

        template<typename... T>
        constexpr Traits::return_type invoke(T&&... args) noexcept {
            return Fn(detail::forward<T>(args)...);
        }
        template<typename... T>
        constexpr Traits::return_type invoke(T&&... args) const noexcept {
            return Fn(detail::forward<T>(args)...);
        }
        
        template<typename... T>
        constexpr Traits::return_type operator()(T&&... args) noexcept {
            return invoke(detail::forward<T>(args)...);
        }
        template<typename... T>
        constexpr Traits::return_type operator()(T&&... args) const noexcept {
            return invoke(detail::forward<T>(args)...);
        }
    };

    template <auto Fn> requires (function_traits_t<decltype(Fn)>::is_member_function && !is_class_v<decltype(Fn)>) 
    struct bind_fn<Fn>{
        using Traits = function_traits_t<decltype(Fn)>; 
        using TempTuple = typename Traits::args_tuple_temp;
        static constexpr bool has_args {Traits::argc > 0};

        template<typename... T>
        constexpr Traits::return_type invoke(const Traits::class_type& ins, T&&... args) noexcept {
            static_assert(is_same_v<TempTuple, tuple<T...>>,"Different Args Input");
            return (ins.*Fn)(detail::forward<T>(args)...);
        }
        template<typename... T>
        constexpr Traits::return_type invoke(const Traits::class_type& ins, T&&... args) const noexcept {
            static_assert(is_same_v<TempTuple, tuple<decay_t<T>...>>,"Different Args Input");
            return (ins.*Fn)(detail::forward<T>(args)...);
        }
        
        
        template<typename... T>
        constexpr Traits::return_type operator()(const Traits::class_type& ins,T&&... args) noexcept {
            return invoke(ins,detail::forward<T>(args)...);
        }
        template<typename... T>
        constexpr Traits::return_type operator()(const Traits::class_type& ins,T&&... args) const noexcept {
            return invoke(ins,detail::forward<T>(args)...);
        }
    };

    template<size_t I,typename T = DefaultState>
    struct bind_to {
        using type = T;
        static constexpr auto Idx {I};
        T value;
        template <typename Ty>
        constexpr bind_to<I,Ty> operator ()(Ty&& v) const {
            return bind_to<I,Ty>{v};
        } 
    };
    
    template<typename T>
    inline constexpr bool is_binder = false_type{};
    template<size_t I,typename T>
    inline constexpr bool is_binder<bind_to<I,T>> = true_type{};
    template<typename T>
    concept Binder = is_binder<T>;
    enum class Pattern_type {
        None,
        Free_function,
        Binded_Free_function,
        Member_function,
        Binded_Member_function,
        Class_field,
        Instanced_Class_field,
        Instanced_Member_function,
        Binded_Instanced_Member_function,
        Functor,
        Binded_Functor,
    };
    
    template <auto Fn, OperationType Op = OperationType::None,Pattern_type T = Pattern_type::None,size_t...> struct Pattern;
    template <auto Fn, OperationType Op,Pattern_type T,size_t... I> struct Pattern_construct;
    template <auto Fn, OperationType Op,size_t... I>
    struct Pattern<Fn,Op,Pattern_type::Free_function,I...> {
        using enum OperationType;
        using Traits = function_traits_t<decltype(Fn)>; 
        static constexpr bool has_args {Traits::argc > 0};
        using TempArgs = conditional_t<has_args,tuple<tuple_element_t<I, typename Traits::args_tuple_temp>...>, Wildcard>;
        static constexpr size_t diff {pack_size_v<typename Traits::args_tuple_temp> - pack_size_v<TempArgs>};

        const Interval_t<Op, typename Traits::return_type> p{};
        
        template<typename... T>
        constexpr bool invoke(T&&... args) const noexcept requires (Op != None) {
            return p.contains(Fn(args...));
        }
        
        template<typename... T>
        constexpr bool operator()(T&&... args) const {
            return invoke(detail::forward<T>(args)...);
        }
    };
    template <auto Fn, OperationType Op,size_t... I>
    struct Pattern<Fn,Op,Pattern_type::Binded_Free_function,I...> {
        using enum OperationType;
        using Traits = function_traits_t<decltype(Fn)>; 
        static constexpr bool has_args {Traits::argc > 0};
        using TempArgs = conditional_t<has_args,tuple<tuple_element_t<I, typename Traits::args_tuple_temp>...>, Wildcard>;
        static constexpr size_t diff {pack_size_v<typename Traits::args_tuple_temp> - pack_size_v<TempArgs>};
        bind_fn<Fn,I...> fn{};
        const Interval_t<Op, typename Traits::return_type> p{};
        
        template<typename... T>
        constexpr bool invoke(T&&... args) const noexcept requires (Op != None) {
            return p.contains(fn(detail::forward<T>(args)...));
        }
        
        template<typename... T>
        constexpr bool operator()(T&&... args) const {
            return invoke(detail::forward<T>(args)...);
        }
    };
    template <auto Fn, OperationType Op,size_t... I>
    struct Pattern<Fn,Op,Pattern_type::Functor,I...> {
        using enum OperationType;
        using Traits = function_traits_t<decltype(Fn)>;
        using args_tuple = typename Traits::args_tuple_temp;
        static constexpr bool has_args {Traits::argc > 0};
        using TempArgs = conditional_t<has_args,tuple<tuple_element_t<I, args_tuple>...>, Wildcard>;
        static constexpr size_t diff {pack_size_v<args_tuple> - pack_size_v<TempArgs>};
        
        const Interval_t<Op, typename Traits::return_type> p{};
        template<typename... T>
        constexpr bool invoke(T&&... args) const noexcept requires (Op != None) {
            return p.contains(Fn(detail::forward(args)...));
        }
        template<typename... T>
        constexpr bool operator()(T&&... args) const {
            return invoke(detail::forward(args)...);
        }
    };
    template <auto Fn, OperationType Op,size_t... I>
    struct Pattern<Fn,Op,Pattern_type::Binded_Functor,I...> {
        using enum OperationType;
        using Traits = function_traits_t<decltype(Fn)>;
        using args_tuple = typename Traits::args_tuple_temp;
        static constexpr bool has_args {Traits::argc > 0};
        using TempArgs = conditional_t<has_args,tuple<tuple_element_t<I, args_tuple>...>, Wildcard>;
        static constexpr size_t diff {pack_size_v<args_tuple> - pack_size_v<TempArgs>};
        bind_fn<Fn,I...> fn;
        const Interval_t<Op, typename Traits::return_type> p{};
        template<typename... T>
        constexpr bool invoke(T&&... args) const noexcept requires (Op != None) {
            return p.contains(fn(detail::forward(args)...));
        }
        template<typename... T>
        constexpr bool operator()(T&&... args) const {
            return invoke(detail::forward(args)...);
        }
    };
    template <auto Fn, OperationType Op,size_t... I>
    struct Pattern<Fn,Op,Pattern_type::Member_function,I...> {
        using enum OperationType;
        using Traits = function_traits_t<decltype(Fn)>;
        using args_tuple = typename Traits::args_tuple_temp;
        static constexpr bool has_args {Traits::argc > 0};
        using TempArgs = conditional_t<has_args,tuple<tuple_element_t<I, args_tuple>...>, Wildcard>;
        static constexpr size_t diff {pack_size_v<args_tuple> - pack_size_v<TempArgs>};
        
        const Interval_t<Op, typename Traits::return_type> p{};
        constexpr bool invoke(const Traits::class_type& ins) const noexcept requires (Op != None) {
            return p.contains((ins.*Fn)());
        }
        constexpr bool operator()(const Traits::class_type& ins) const {
            return invoke(ins);
        }
    };
    template <auto Fn, OperationType Op,size_t... I>
    struct Pattern<Fn,Op,Pattern_type::Binded_Member_function,I...> {
        using enum OperationType;
        using Traits = function_traits_t<decltype(Fn)>;
        using args_tuple = typename Traits::args_tuple_temp;
        static constexpr bool has_args {Traits::argc > 0};
        using TempArgs = conditional_t<has_args,tuple<tuple_element_t<I, args_tuple>...>, Wildcard>;
        static constexpr size_t diff {pack_size_v<args_tuple> - pack_size_v<TempArgs>};
        bind_fn<Fn,I...> fn;
        const Interval_t<Op, typename Traits::return_type> p{};
        constexpr bool invoke(const Traits::class_type& ins) const noexcept requires (Op != None) {
            return p.contains(fn(ins));
        }
        constexpr bool operator()(const Traits::class_type& ins) const {
            return invoke(ins);
        }
    };
    template <auto Fn, OperationType Op,size_t... I>
    struct Pattern<Fn,Op,Pattern_type::Instanced_Member_function,I...> {
        using enum OperationType;
        using Traits = function_traits_t<decltype(Fn)>;
        using args_tuple = typename Traits::args_tuple_temp;
        static constexpr bool has_args {Traits::argc > 0};
        using TempArgs = conditional_t<has_args,tuple<tuple_element_t<I, args_tuple>...>, Wildcard>;
        static constexpr size_t diff {pack_size_v<args_tuple> - pack_size_v<TempArgs>};
        const Traits::class_type& ins;
        const Interval_t<Op, typename Traits::return_type> p{};
        template<typename... T>
        constexpr bool invoke(T&&... args) const noexcept requires (Op != None) {
            return p.contains((ins.*Fn)(detail::forward<T>(args)...));
        }
        template<typename... T>
        constexpr bool operator()(T&&... args) const {
            return invoke(detail::forward<T>(args)...);
        }
    };
    template <auto Fn, OperationType Op,size_t... I>
    struct Pattern<Fn,Op,Pattern_type::Binded_Instanced_Member_function,I...> {
        using enum OperationType;
        using Traits = function_traits_t<decltype(Fn)>;
        using args_tuple = typename Traits::args_tuple_temp;
        static constexpr bool has_args {Traits::argc > 0};
        using TempArgs = conditional_t<has_args,tuple<tuple_element_t<I, args_tuple>...>, Wildcard>;
        static constexpr size_t diff {pack_size_v<args_tuple> - pack_size_v<TempArgs>};
        const Traits::class_type& ins;
        bind_fn<Fn,I...> fn;
        const Interval_t<Op, typename Traits::return_type> p{};
        template<typename... T>
        constexpr bool invoke(T&&... args) const noexcept requires (Op != None) {
            return p.contains(fn(ins,detail::forward<T>(args)...));
        }
        template<typename... T>
        constexpr bool operator()(T&&... args) const {
            return invoke(detail::forward<T>(args)...);
        }
    };
    
    template <typename ClassType, typename MemType, MemType ClassType::*Field, OperationType Op> requires (!is_member_function_pointer_v<decltype(Field)>) 
    struct Pattern<Field,Op,Pattern_type::Class_field> {
        using enum OperationType;
        const Interval_t<Op, MemType> p{};
        
        constexpr bool invoke(const ClassType& ins) const noexcept requires (Op != None) {
            return p.contains(ins.*Field);
        }
        
        constexpr bool operator()(const ClassType& ins) const {
            return invoke(ins);
        }
    };
    template <typename ClassType, typename MemType, MemType ClassType::*Field, OperationType Op> requires (!is_member_function_pointer_v<decltype(Field)>) 
    struct Pattern<Field,Op,Pattern_type::Instanced_Class_field> {
        using enum OperationType;
        const ClassType& ins{};
        const Interval_t<Op, MemType> p{};
        
        constexpr bool invoke() const noexcept requires (Op != None) {
            return p.contains(ins.*Field);
        }
        
        constexpr bool operator()() const {
            return invoke();
        }
    };
    
    template <typename Ret,typename... Args,Ret (Fn)(Args...),size_t... I>
    struct Pattern_construct<Fn,OperationType::None,Pattern_type::None,I...> {
        using enum OperationType;
        using pTraits = function_traits_t<decltype(Fn)>;
        using TempTuple = typename pTraits::args_tuple_temp;
        template<OperationType Op>
        using return_t = Pattern<Fn,Op,Pattern_type::Free_function,I...>;
        constexpr return_t<lt> operator<(pTraits::return_type&& rhs) const noexcept {
            return return_t<lt>{rhs};
        }
        constexpr return_t<lte> operator<=(pTraits::return_type&& rhs) const noexcept {
            return return_t<lte>{rhs};
        }
        constexpr return_t<gt> operator>(pTraits::return_type&& rhs) const noexcept {
            return return_t<gt>{rhs};
        }
        constexpr return_t<gte> operator>=(pTraits::return_type&& rhs) const noexcept {
            return return_t<gte>{rhs};
        }
        constexpr return_t<eq> operator==(pTraits::return_type&& rhs) const noexcept {
            return return_t<eq>{rhs};
        }
        constexpr return_t<neq> operator!=(pTraits::return_type&& rhs) const noexcept {
            return return_t<neq>{rhs};
        }
        constexpr decltype(auto) operator==(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{rhs};
        }
        constexpr auto operator!=(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{rhs};
        }
        consteval auto operator()(tuple_element_t<I,TempTuple>&&... args) const noexcept {
            return Pattern_construct<Fn,None,Pattern_type::Binded_Free_function,I...>{(detail::forward<tuple_element_t<I,TempTuple>>(args))...};
        }
        template<typename... Ty> requires ((Binder<Ty> && ...))
        consteval auto operator()(Ty&&... args) const noexcept {
            static_assert((is_convertible_v<typename Ty::type, tuple_element_t<Ty::Idx,TempTuple>> && ...));
            return Pattern_construct<Fn,None,Pattern_type::Binded_Free_function,Ty::Idx...>{(detail::forward<typename Ty::type>(args.value))...};
        }
    };
    template <auto Fn,size_t... I> requires (function_traits_t<decltype(Fn)>::is_member_function)
    struct Pattern_construct<Fn,OperationType::None,Pattern_type::None,I...> {
        using enum OperationType;
        using pTraits = function_traits_t<decltype(Fn)>;
        using TempTuple = typename pTraits::args_tuple_temp;
        static constexpr bool is_functor = is_class_v<decltype(Fn)>;
        template<OperationType Op>
        using return_t = Pattern<Fn,Op,is_functor ? Pattern_type::Functor : Pattern_type::Member_function,I...>;
        constexpr return_t<lt> operator<(pTraits::return_type&& rhs) const noexcept {
            return return_t<lt>{rhs};
        }
        constexpr return_t<lte> operator<=(pTraits::return_type&& rhs) const noexcept {
            return return_t<lte>{rhs};
        }
        constexpr return_t<gt> operator>(pTraits::return_type&& rhs) const noexcept {
            return return_t<gt>{rhs};
        }
        constexpr return_t<gte> operator>=(pTraits::return_type&& rhs) const noexcept {
            return return_t<gte>{rhs};
        }
        constexpr return_t<eq> operator==(pTraits::return_type&& rhs) const noexcept {
            return return_t<eq>{rhs};
        }
        constexpr return_t<neq> operator!=(pTraits::return_type&& rhs) const noexcept {
            return return_t<neq>{rhs};
        }
        constexpr decltype(auto) operator==(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{rhs};
        }
        constexpr auto operator!=(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{rhs};
        }

        consteval auto operator()(tuple_element_t<I,TempTuple>&&... args) const noexcept {
            return Pattern_construct<Fn,None,is_functor ? Pattern_type::Binded_Functor : Pattern_type::Binded_Member_function,I...>{(detail::forward<tuple_element_t<I,TempTuple>>(args))...};
        }
        template<typename... Ty> requires ( (Binder<Ty> && ...))
        consteval auto operator()(Ty&&... args) const noexcept {
            static_assert((is_convertible_v<typename Ty::type, tuple_element_t<Ty::Idx,TempTuple>> && ...));
            return Pattern_construct<Fn,None,is_functor ? Pattern_type::Binded_Functor : Pattern_type::Binded_Member_function,Ty::Idx...>{(detail::forward<typename Ty::type>(args.value))...};
        }
        constexpr auto operator()(const pTraits::class_type& ins) const noexcept requires (!is_functor) {
            return Pattern_construct<Fn,None,Pattern_type::Instanced_Member_function>{ins};
        }
        consteval auto operator()(const pTraits::class_type& ins,tuple_element_t<I,TempTuple>&&... args) const noexcept requires (sizeof...(I) > 0 && !is_functor) {
            return Pattern_construct<Fn,None,Pattern_type::Binded_Instanced_Member_function,I...>{ins,{(detail::forward<tuple_element_t<I,TempTuple>>(args))...}};
        }
        template<typename... Ty> requires ((Binder<Ty> && ...) && !is_functor)
        constexpr auto operator()(const pTraits::class_type& ins,Ty&&... args) const noexcept {
            static_assert((is_convertible_v<typename Ty::type, tuple_element_t<Ty::Idx,TempTuple>> && ...));
            return Pattern_construct<Fn,None,Pattern_type::Binded_Instanced_Member_function,Ty::Idx...>{ins,(detail::forward<typename Ty::type>(args.value))...};
        }
        // template<class ClassT> requires ( is_class_v<ClassT> && !Binder<ClassT>)

    };
    
    template <typename ClassType, typename MemType, MemType ClassType::*Field> requires (!function_traits_t<decltype(Field)>::is_member_function)
    struct Pattern_construct<Field,OperationType::None,Pattern_type::None> {

        using enum OperationType;
        template<OperationType Op>
        using return_t = Pattern<Field, Op,Pattern_type::Class_field>;
        constexpr return_t<lt> operator<(MemType&& rhs) const noexcept {
            return return_t<lt>{rhs};
        }
        constexpr return_t<lte> operator<=(MemType&& rhs) const noexcept {
            return return_t<lte>{rhs};
        }
        constexpr return_t<gt> operator>(MemType&& rhs) const noexcept {
            return return_t<gt>{rhs};
        }
        constexpr return_t<gte> operator>=(MemType&& rhs) const noexcept {
            return return_t<gte>{rhs};
        }
        constexpr return_t<eq> operator==(MemType&& rhs) const noexcept {
            return return_t<eq>{rhs};
        }
        constexpr return_t<neq> operator!=(MemType&& rhs) const noexcept {
            return return_t<neq>{rhs};
        }
        constexpr decltype(auto) operator==(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{rhs};
        }
        constexpr auto operator!=(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{rhs};
        }
        
        consteval auto operator()(const ClassType& ins) const noexcept {
            return Pattern_construct<Field,None,Pattern_type::Instanced_Class_field>{ins};
        }
    };
    template <typename ClassType, typename MemType, MemType ClassType::*Field>
    struct Pattern_construct<Field,OperationType::None,Pattern_type::Instanced_Class_field> {
        using enum OperationType;
        const ClassType& ins;
        template<OperationType Op>
        using return_t = Pattern<Field, Op,Pattern_type::Instanced_Class_field>;
        constexpr return_t<lt> operator<(MemType&& rhs) const noexcept {
            return return_t<lt>{ins,rhs};
        }
        constexpr return_t<lte> operator<=(MemType&& rhs) const noexcept {
            return return_t<lte>{ins,rhs};
        }
        constexpr return_t<gt> operator>(MemType&& rhs) const noexcept {
            return return_t<gt>{ins,rhs};
        }
        constexpr return_t<gte> operator>=(MemType&& rhs) const noexcept {
            return return_t<gte>{ins,rhs};
        }
        constexpr return_t<eq> operator==(MemType&& rhs) const noexcept {
            return return_t<eq>{ins,rhs};
        }
        constexpr return_t<neq> operator!=(MemType&& rhs) const noexcept {
            return return_t<neq>{ins,rhs};
        }
        constexpr auto operator==(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{ins,rhs};
        }
        constexpr auto operator!=(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{ins,rhs};
        }
    };

    template <auto Fn,size_t... I> 
    struct Pattern_construct<Fn,OperationType::None,Pattern_type::Binded_Free_function,I...> {
        using enum OperationType;
        using pTraits = function_traits_t<decltype(Fn)>;

        bind_fn<Fn,I...> c{};
        template<OperationType Op>
        using return_t = Pattern<Fn,Op,Pattern_type::Binded_Free_function,I...>;
        constexpr return_t<lt> operator<(pTraits::return_type&& rhs) const noexcept {
            return return_t<lt>{c,rhs};
        }
        constexpr return_t<lte> operator<=(pTraits::return_type&& rhs) const noexcept {
            return return_t<lte>{c,rhs};
        }
        constexpr return_t<gt> operator>(pTraits::return_type&& rhs) const noexcept {
            return return_t<gt>{c,rhs};
        }
        constexpr return_t<gte> operator>=(pTraits::return_type&& rhs) const noexcept {
            return return_t<gte>{c,rhs};
        }
        constexpr return_t<eq> operator==(pTraits::return_type&& rhs) const noexcept {
            return return_t<eq>{c,rhs};
        }
        constexpr return_t<neq> operator!=(pTraits::return_type&& rhs) const noexcept {
            return return_t<neq>{c,rhs};
        }
        constexpr decltype(auto) operator==(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{c,rhs};
        }
        constexpr auto operator!=(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{c,rhs};
        }
    };
    template <auto Fn,size_t... I> 
    struct Pattern_construct<Fn,OperationType::None,Pattern_type::Binded_Functor,I...> {
        using enum OperationType;
        using pTraits = function_traits_t<decltype(Fn)>;

        bind_fn<Fn,I...> c{};
        template<OperationType Op>
        using return_t = Pattern<Fn,Op,Pattern_type::Binded_Free_function,I...>;
        constexpr return_t<lt> operator<(pTraits::return_type&& rhs) const noexcept {
            return return_t<lt>{c,rhs};
        }
        constexpr return_t<lte> operator<=(pTraits::return_type&& rhs) const noexcept {
            return return_t<lte>{c,rhs};
        }
        constexpr return_t<gt> operator>(pTraits::return_type&& rhs) const noexcept {
            return return_t<gt>{c,rhs};
        }
        constexpr return_t<gte> operator>=(pTraits::return_type&& rhs) const noexcept {
            return return_t<gte>{c,rhs};
        }
        constexpr return_t<eq> operator==(pTraits::return_type&& rhs) const noexcept {
            return return_t<eq>{c,rhs};
        }
        constexpr return_t<neq> operator!=(pTraits::return_type&& rhs) const noexcept {
            return return_t<neq>{c,rhs};
        }
        constexpr decltype(auto) operator==(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{c,rhs};
        }
        constexpr auto operator!=(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{c,rhs};
        }
    };

    template <auto Fn,size_t... I>
    struct Pattern_construct<Fn,OperationType::None,Pattern_type::Binded_Member_function,I...> {
        using enum OperationType;
        using pTraits = function_traits_t<decltype(Fn)>;

        bind_fn<Fn,I...> c{};
        template<OperationType Op>
        using return_t = Pattern<Fn,Op,Pattern_type::Binded_Member_function,I...>;
        constexpr return_t<lt> operator<(pTraits::return_type&& rhs) const noexcept {
            return return_t<lt>{c,rhs};
        }
        constexpr return_t<lte> operator<=(pTraits::return_type&& rhs) const noexcept {
            return return_t<lte>{c,rhs};
        }
        constexpr return_t<gt> operator>(pTraits::return_type&& rhs) const noexcept {
            return return_t<gt>{c,rhs};
        }
        constexpr return_t<gte> operator>=(pTraits::return_type&& rhs) const noexcept {
            return return_t<gte>{c,rhs};
        }
        constexpr return_t<eq> operator==(pTraits::return_type&& rhs) const noexcept {
            return return_t<eq>{c,rhs};
        }
        constexpr return_t<neq> operator!=(pTraits::return_type&& rhs) const noexcept {
            return return_t<neq>{c,rhs};
        }
        constexpr decltype(auto) operator==(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{c,rhs};
        }
        constexpr auto operator!=(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{c,rhs};
        }
    };
    template <auto Fn> 
    struct Pattern_construct<Fn,OperationType::None,Pattern_type::Instanced_Member_function> {
        using enum OperationType;
        using pTraits = function_traits_t<decltype(Fn)>;
        const pTraits::class_type& ins;

        template<OperationType Op>
        using return_t = Pattern<Fn,Op,Pattern_type::Instanced_Member_function>;
        constexpr return_t<lt> operator<(pTraits::return_type&& rhs) const noexcept {
            return return_t<lt>{ins,rhs};
        }
        constexpr return_t<lte> operator<=(pTraits::return_type&& rhs) const noexcept {
            return return_t<lte>{ins,rhs};
        }
        constexpr return_t<gt> operator>(pTraits::return_type&& rhs) const noexcept {
            return return_t<gt>{ins,rhs};
        }
        constexpr return_t<gte> operator>=(pTraits::return_type&& rhs) const noexcept {
            return return_t<gte>{ins,rhs};
        }
        constexpr return_t<eq> operator==(pTraits::return_type&& rhs) const noexcept {
            return return_t<eq>{ins,rhs};
        }
        constexpr return_t<neq> operator!=(pTraits::return_type&& rhs) const noexcept {
            return return_t<neq>{ins,rhs};
        }
        constexpr decltype(auto) operator==(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{ins,rhs};
        }
        constexpr auto operator!=(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{ins,rhs};
        }
    };
    template <auto Fn,size_t... I> 
    struct Pattern_construct<Fn,OperationType::None,Pattern_type::Binded_Instanced_Member_function,I...> {
        using enum OperationType;
        using pTraits = function_traits_t<decltype(Fn)>;
        using TempTuple = typename pTraits::args_tuple_temp;
        using TempArgs = conditional_t<(pTraits::argc > 0),tuple<tuple_element_t<I, TempTuple>...>, Wildcard>; 
        static constexpr Pattern_type is_mem_fn {Pattern_type::Binded_Instanced_Member_function};
        const pTraits::class_type& ins;
        bind_fn<Fn,I...> c{};
        template<OperationType Op>
        using return_t = Pattern<Fn,Op,Pattern_type::Binded_Instanced_Member_function,I...>;
        constexpr return_t<lt> operator<(pTraits::return_type&& rhs) const noexcept {
            return return_t<lt>{ins,c,rhs};
        }
        constexpr return_t<lte> operator<=(pTraits::return_type&& rhs) const noexcept {
            return return_t<lte>{ins,c,rhs};
        }
        constexpr return_t<gt> operator>(pTraits::return_type&& rhs) const noexcept {
            return return_t<gt>{ins,c,rhs};
        }
        constexpr return_t<gte> operator>=(pTraits::return_type&& rhs) const noexcept {
            return return_t<gte>{ins,c,rhs};
        }
        constexpr return_t<eq> operator==(pTraits::return_type&& rhs) const noexcept {
            return return_t<eq>{ins,c,rhs};
        }
        constexpr return_t<neq> operator!=(pTraits::return_type&& rhs) const noexcept {
            return return_t<neq>{ins,c,rhs};
        }
        constexpr decltype(auto) operator==(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{ins,c,rhs};
        }
        constexpr auto operator!=(concepts::is_range_instance auto&& rhs) const noexcept {
            constexpr auto& op = remove_cvref_t<decltype(rhs)>::op;
            return return_t<op>{ins,c,rhs};
        }
    };
    
    
    
    template <typename TargetType, typename KeyType>
    [[nodiscard]] constexpr bool evaluate_match(const TargetType& target, KeyType& key) noexcept {
        using TargetDecay = decay_t<TargetType>;
        using KeyDecay    = decay_t<KeyType>;

        if constexpr (is_same_v<KeyDecay,Wildcard>) {
            return true;
        } else 
        if constexpr (is_type_pred<KeyDecay>) {
            return is_same_v<typename KeyDecay::type, typename TargetDecay::type>;
        } else 
        if constexpr (concepts::ContainsPred<KeyType, TargetType>) {
            return key.contains(target);
        } else 
        if constexpr (requires { {key(target)} -> convertible_to<bool>; } ) {
            return key(target);
        } else 
        if constexpr (requires { { target == key } -> convertible_to<bool>; }) {
            return target == key;
        } else 
        {
            return false;
        }
    }

    template <typename ActionType, typename ContextType> 
    struct invoke_action{
        using FnTrait      = function_traits_t<ActionType>;
        static constexpr size_t argc {FnTrait::argc};
        static constexpr bool is_function {FnTrait::is_function || FnTrait::is_member_function};

        static constexpr decltype(auto) invoke(ActionType&& action,const ContextType& ctx) noexcept requires (is_function) {
            using CleanContext = remove_cvref_t<ContextType>;
            if constexpr (argc == 0) {
                return detail::forward<ActionType>(action)();
            } else 
            if constexpr (argc == 1) {
                return detail::forward<ActionType>(action)(ctx);
            } else 
            if constexpr (argc > 1) {
                using FnArgsTuple = typename FnTrait::args_tuple;
                using ResultSequence = get_indices_from_t<FnArgsTuple, CleanContext>;
                
                return apply_index(detail::forward<ActionType>(action), ctx, ResultSequence{});
            } else {
                return apply_index(detail::forward<ActionType>(action), ctx, make_index_sequence<tuple_size_v<ContextType>>{});
            }
        }
        static constexpr decltype(auto) invoke(ActionType&& action,const ContextType&) noexcept requires (!is_function) {
            return detail::forward<ActionType>(action);
        }
    };
    template <typename ActionType, typename ContextType> requires (is_scalar_v<ActionType>) 
    struct invoke_action<ActionType,ContextType>{
        static constexpr decltype(auto) invoke(ActionType action,const ContextType&) noexcept {
            return static_cast<ActionType>(action);
        }
    };
    template <typename ActionType, typename ContextType> 
    inline constexpr decltype(auto) execute_action(ActionType&& action, const ContextType& ctx) noexcept {
        return invoke_action<ActionType,ContextType>::invoke(detail::forward<ActionType>(action),ctx);
    }


    // ============================================================================
    // CASE STORAGE
    // ============================================================================

    template <typename KeyType = DefaultState, typename ActionType = DefaultState>
    struct ImplCase {
        static constexpr bool isDefaultKey    = !is_same_v<KeyType, DefaultState>;
        static constexpr bool isDefaultAction = !is_same_v<ActionType, DefaultState>;
        using Key_t = KeyType;
        using Action_t = ActionType;

        const KeyType key;
        const ActionType action;
        
        constexpr ImplCase() = delete;

        constexpr ImplCase(const KeyType& k) noexcept requires (isDefaultKey)
        : key(k), 
        action(DefaultState{}) 
        {}
        constexpr ImplCase(KeyType&& k) noexcept requires (isDefaultKey)
        : key(detail::forward<KeyType>(k)),
        action(DefaultState{}) 
        {}
        
        template <typename K, typename A>
        constexpr ImplCase(K&& k, A&& a) noexcept requires (isDefaultKey)
        : key(detail::forward<K>(k)), action(detail::forward<A>(a)) {}

        template <typename NewAction>
        constexpr auto operator>>(NewAction&& new_action) noexcept requires (isDefaultKey && !isDefaultAction) 
        {
            using Action_t = decay_t<NewAction>;
            return ImplCase<KeyType, Action_t>(
                detail::move(key),
                detail::forward<Action_t>(new_action)
            );
        }
        template<typename T>
        explicit operator T() {
            return &action;
        }
    };
    template<typename Key>
    ImplCase(Key) -> ImplCase<Key>;

    template <StaticLabel LabelID, typename KeyType = DefaultState, typename ActionType = DefaultState>
    struct ImplLabelCase : ImplCase<KeyType,ActionType> {
        using base = ImplCase<KeyType,ActionType>;
        using base::action;
        using base::key;
        using this_type = ImplLabelCase<LabelID,KeyType,ActionType>;
        static constexpr auto label = LabelID;
        
        constexpr ImplLabelCase(const KeyType& k) noexcept requires (base::isDefaultKey)
        : base(k,DefaultState{}) 
        {}
        constexpr ImplLabelCase(KeyType&& k) noexcept requires (base::isDefaultKey)
        : base(detail::forward<KeyType>(k),DefaultState{}) 
        {}
        
        template <typename K, typename A>
        constexpr ImplLabelCase(K&& k, A&& a) noexcept requires (base::isDefaultKey)
        : base(detail::forward<K>(k),detail::forward<A>(a)) {}


        template <typename NewAction>
        constexpr auto operator>>(NewAction&& new_action) noexcept requires (base::isDefaultKey && !base::isDefaultAction)
        {
            using Action_t = decay_t<NewAction> ;
            return ImplLabelCase<LabelID,KeyType, Action_t>(
                detail::move(key), 
                detail::forward<NewAction>(new_action)
            );
        }
    };

    // ============================================================================
    //                               WRAPPERS 
    // ============================================================================
    

    template <typename T>
    struct get_return_type { using type = remove_cvref_t<T>;};
    
    template <>
    struct get_return_type<fallthrough_t> {
        using type = Wildcard;
    };
    template <>
    struct get_return_type<goto_hash_t> {
        using type = goto_hash_t;
    };
    template <>
    struct get_return_type<void> {
        using type = void;
    };
    
    template <auto LabelID>
    struct get_return_type<goto_case_t<LabelID>> {
        using type = goto_case_t<LabelID>;//decltype(LabelID);
    };
    template <typename T>
    using get_return_type_t = get_return_type<T>::type; 


    template<typename TargetType,typename ReturnType>
    struct State {
        size_t next_idx;
        TargetType current_target;
        bool jump_signal;
        bool matched;
        ReturnType result;
    };
    template <typename T>
    constexpr decltype(auto) get_action(auto&& v) noexcept {
        if constexpr (requires { v.action; }) {
            return (v.action);
        } else {
            return detail::forward<decltype(v)>(v);
        }
    }

    template<typename StoreCases,typename ActionType,typename TargetType,typename ReturnType>
    constexpr void Dispatch(const ActionType& action,State<TargetType,ReturnType>& current_state) noexcept {
        constexpr auto TotalCases = pack_size_v<StoreCases>;
        auto& [next_idx, current_target,jump_signal,matched,result] = current_state;
        
        using RawActionResult = decltype(execute_action(
            detail::declval<ActionType>(), 
            detail::declval<TargetType>()
        ));
        if constexpr (is_same_v<RawActionResult, void> || is_same_v<RawActionResult, Wildcard>) {
            execute_action(action, current_target);
            matched=true;
            return;
        } else {
            decltype(auto) action_result = execute_action(action, current_target);
            using CaseActionDecay = get_return_type_t<decltype(action_result)>;

            // Signal 1: Static Goto
            if constexpr (concepts::IsStaticGotoSignal<CaseActionDecay>) {
                constexpr size_t comptime_index = find_index_v<[]<typename T>{return T::label;}, CaseActionDecay::label, StoreCases>;
                static_assert(TotalCases >= comptime_index); 
                next_idx = comptime_index;
                jump_signal = true;
            } else 
            // Signal 2: Dynamic Goto
            if constexpr (concepts::IsDynamicGotoSignal<CaseActionDecay>) {
                const size_t active_index = find_by_value<[]<typename T>{return T::label;}, StaticLabel, StoreCases>( 
                    action_result.label,
                    make_index_sequence<TotalCases>{}
                );
                if (active_index >= TotalCases) {
                    __builtin_unreachable();
                    return;
                }
                next_idx = active_index;
                jump_signal = true;
                return;
            } else 
            // Signal 3: Fallthrough
            if constexpr (concepts::IsFallthroughSignal<CaseActionDecay>) {
                next_idx = next_idx + 1;
                jump_signal = true;
                return;
            } else 
            // Return Value
            {
                matched = true;
                result = detail::move(action_result);
            }
        }
    }

    template<size_t I,typename StoreCases,typename Keys,typename Actions,typename State> 
    constexpr void evaluateCase(const Keys& key,const Actions& action,State& state) noexcept {
        if (state.jump_signal || evaluate_match(state.current_target, key))
        { return Dispatch<StoreCases>(action,state); }
        state.next_idx = I + 1;
    }

    template<size_t Low,size_t High,typename StoreCases,typename Keys,typename Actions,typename State>
    constexpr void DispatchCase (const Keys& keys,const Actions& actions,State& state) noexcept {
        constexpr size_t Range = High - Low;      
        #define DCASE(IDX) \
        case(Low + IDX):   \
        if constexpr (Low + IDX < High) {           \
            const auto& key    = get<Low + IDX>(keys); \
            const auto& action = get<Low + IDX>(actions); \
            return evaluateCase<Low + IDX,StoreCases>(key,action,state);  \
            break;                                  \
        }
        switch(state.next_idx) {
            DCASE(0)
            DCASE(1)
            DCASE(2)
            DCASE(3)
            DCASE(4)
            DCASE(5)
            DCASE(6)
            DCASE(7)
            default: 
            if constexpr (Range >= 8) {
                constexpr size_t Mid = Low + (High - Low) / 2;
                if (state.next_idx < Mid) {
                    return DispatchCase<Low, Mid,StoreCases>(keys,actions,state);
                } else {
                    return DispatchCase<Mid, High,StoreCases>(keys,actions,state);
                }
            } else {
                __builtin_unreachable();
            }
        }
        #undef DCASE
    }

    template <typename TargetType, typename... Cases>
    struct match_t {
        static constexpr size_t TotalCases    = sizeof...(Cases);
        static constexpr bool defaultCases   = TotalCases == 0;
        static constexpr bool is_configured  = !defaultCases;

        static constexpr size_t TotalCasesIndex = is_configured ? TotalCases - 1 : 0;
        static constexpr size_t LastCaseIndex = TotalCasesIndex;
        
        using StoreTarget = TargetType;
        using StoreCases = tuple<remove_cvref_t<Cases>...>;
        using StoreKey = tuple<typename Cases::Key_t...>;
        using StoreAction = tuple<typename Cases::Action_t...>;
        
        using CasesIndex = make_index_sequence<TotalCases>;
        using LastCaseType  = tuple_element_t<LastCaseIndex, StoreAction>;

        using RawReturnType = decltype(execute_action(
            detail::declval<LastCaseType>(), 
            detail::declval<TargetType>()
        ));
        using ReturnType = get_return_type_t<RawReturnType>;
        using CleanReturnType = conditional_t<is_same_v<ReturnType, void>, Wildcard, ReturnType>;
        
        using State_t = State<conditional_t<is_scalar_v<StoreTarget>,StoreTarget,StoreTarget&>,CleanReturnType>;
        
        
        StoreTarget target;
        const StoreKey keys;
        const StoreAction actions;
        
        constexpr match_t(match_t&& other) noexcept 
        : target(other.target),
        keys(other.keys),
        actions(other.actions)
        {}
        template<typename ST>
        constexpr match_t(ST&& t,Cases&&... cases) noexcept : 
        target(static_cast<fwd_like_t<decltype(t), StoreTarget>>(t)),  
        keys(detail::move(cases.key)...),
        actions(detail::move(cases.action)...)
        {}

        constexpr ReturnType run() noexcept requires (TotalCases > 1) {
            const auto& DefaultCase = get<LastCaseIndex>(actions);
            State_t state{.next_idx= 0 ,.current_target= target ,.jump_signal= false ,.matched= false,.result={}};
            while (state.next_idx < TotalCasesIndex) {
                DispatchCase<0,TotalCasesIndex,StoreCases>(keys,actions,state);
                if (state.matched) break;
            }
            
            if constexpr (is_same_v<CleanReturnType, void> || is_same_v<CleanReturnType, Wildcard>) {
                return state.matched ? 
                void(0) : 
                execute_action(get_action<decltype(DefaultCase)>(DefaultCase), target);
            } else {
                return state.matched ? 
                state.result : 
                execute_action(get_action<decltype(DefaultCase)>(DefaultCase), target);
            }
        }
        
        
        constexpr ReturnType run() const noexcept requires (TotalCases == 1) {
            auto& DefaultCase = get<LastCaseIndex>(actions);
            return is_same_v<CleanReturnType, void> || is_same_v<CleanReturnType, Wildcard> ? 
            ReturnType(0) : 
            execute_action(try_cast<decltype(DefaultCase)>(DefaultCase), target);
        }
            
        template<typename T>
        constexpr operator T() && requires(TotalCases >= 1)  {
            return this->run();
        }
        constexpr auto operator()() noexcept requires(TotalCases >= 1) {
            return this->run();
        }
    };
    template<typename T> 
    match_t(T) -> match_t<T>;
    template<typename T,typename... C> 
    match_t(T,C...) -> match_t<T,C...>;
    

    template <typename TargetType = DefaultState>
    struct match_construct {
        using StoreTarget = conditional_t<is_scalar_v<remove_reference_t<TargetType>>,const remove_reference_t<TargetType>, const remove_reference_t<TargetType>&>;
        StoreTarget target;

        template<typename... Cases>
        constexpr auto operator()(Cases&&... t) const noexcept {
            return match_t<StoreTarget,Cases...>{detail::move(target),detail::forward<Cases>(t)...};
        }
    };
    template <>
    struct match_construct<DefaultState> {
        template<typename T>
        constexpr match_construct<T> operator()(T&& t) const noexcept {
            return match_construct<T>{detail::forward<T>(t)};
        }
    };
}

inline constexpr auto __ = detail::Wildcard{};
inline constexpr auto match = detail::match_construct{};
inline constexpr auto Var = detail::Interval_t{};
template <typename T>
inline constexpr auto is_t = detail::TypePred<T>{};
template <size_t I>
inline constexpr auto bind_t = detail::bind_to<I>{};

template<auto F,size_t... I>
inline constexpr auto pred = detail::Pattern_construct<F,detail::OperationType::None,detail::Pattern_type::None,I...>{};

template <detail::StaticLabel LabelID> 
inline constexpr detail::goto_hash_t Goto = detail::goto_hash_t{LabelID};
template <detail::StaticLabel LabelID> 
inline constexpr detail::goto_case_t<LabelID> Goto_v = detail::goto_case_t<LabelID>{};

template <bool decay = false,typename T> 
constexpr decltype(auto) get_type(T&&) noexcept {
    if constexpr (true) return detail::TypePred<detail::decay_t<T>>{};
    else return detail::TypePred<T>{};
}
template <typename T> 
constexpr auto Case(T&& __val) noexcept {
    using Key_t = detail::decay_t<T>;
    return detail::ImplCase<Key_t>(detail::forward<T>(__val)); 
}
template <detail::StaticLabel LabelID,typename T> 
constexpr auto Case(T&& __val) noexcept { 
    using Key_t = detail::decay_t<T>;
    return detail::ImplLabelCase<LabelID, Key_t>(detail::forward<T>(__val)); 
}

void showcase_numeric_and_ranges(int score) {
    std::printf("\n=== 1. Numeric & Range Pattern matching ===\n");
    // std::size_t score2 = 2;
    std::string_view result = match(score) (
        Case(100)              >> "Perfect Score!",
        Case(90 < Var <= 99)   >> "Grade: A",
        Case(80 <= Var <= 89)  >> "Grade: B",
        Case(70 < Var < 79)    >> "Grade: C",
        Case(__) >> "Grade: Fail"
    );

    std::printf("Score [%d] -> %.*s\n", score, static_cast<int>(result.size()), result.data());
}
detail::tuple<std::string_view,std::string_view,std::size_t> hash_labels(std::string_view command) {
    int restart = 1;
    std::size_t cmd_hash = detail::fnv1a_hash(command.data(), command.size());

    return {command, match(command) (
        Case<"start">("start") >> "System Starting...",
        Case<"stop"> ("stop")  >>  [&](const std::string_view& cmd) {
            std::printf("%.*s\n", static_cast<int>(cmd.size()), cmd.data()); 
            return restart == 0 ? Goto<"err"> : Goto<"restart">;
        },
        Case("pause")               >> "System Paused.",
        Case<"restart">("restart")  >> [&]{
            std::printf("%s\n","restarting...");
            return Goto<"start">; 
        },
        Case<"err">(__)             >> "err"
        
    ),cmd_hash};

    
}

constexpr bool is_even(int val) { return val % 2 == 0; }
constexpr bool is_positive(int val) { return val > 0; }
template<typename T>
constexpr T add(T val,T val2) { return val + val2; }

static_assert((pred<[](int i1,int i2){return i1 + i2;},1>(2) == 4)(2));
// Class for testing Member Functions
struct User {
    std::string_view name;
    int age;
    bool active;
    
    constexpr bool is_adult() const { return age >= 18; }
    constexpr bool is_active() const { return active; }
    constexpr bool echo(bool v) const { return v; }
    // constexpr ~User() {}
    // constexpr auto destroy() { this->~User();}
};
// static_assert((detail::Pattern<&User::is_adult,detail::OperationType::None>{} == 2).contains());

// Class with validator methods
struct Validator {
    int min_threshold = 50;

    constexpr bool exceeds_threshold(int val) const {
        return val > min_threshold;
    }
};

int main () {
    std::printf(
    "=================================================\n"
    "        PATTERN MATCHING LIBRARY SHOWCASE         \n"
    "=================================================\n"
    "=== Free Function & Member Function matching ===\n");

    // -------------------------------------------------------------
    // 1. Standalone / Free Function Evaluation
    // -------------------------------------------------------------
    int number = 42;
    std::string_view num_res = match(number) (
        Case(pred<&is_even> == true)     >> [] { return "Even Number"; },
        Case(pred<&is_positive> == true) >> [] { return "Positive Odd Number"; },
        Case(__) >> [] { return "Other"; }
    );
    std::printf("Number %d -> %.*s\n", number, static_cast<int>(num_res.size()), num_res.data());

    // -------------------------------------------------------------
    // 2. Unbound Member Function Evaluation (Target is the Instance)
    // -------------------------------------------------------------
    constexpr User u1{"Alice", 21, true};
    auto bp = detail::bind_fn<[](int ss1,const char* s1,int ss2,const char* s2){ std::printf("%.*s -> %.*s\n",ss1,s1,ss2,s2);}>{};
    static_assert(
        match(User{"ha",22,false}) (
            Case(pred<&User::echo,0>(true) == true)  >> "echo",
            Case(pred<&User::is_adult> == true)                 >> "Adult User",
            Case(pred<&User::active> == true)                 >> "Active Minor",
            Case(__)                                          >> "Inactive Minor"
        ) == std::string_view("echo")
    );
    std::string_view user_res = match(u1) (
        Case(pred<&User::is_adult> == true)  >> "Adult User",
        Case(pred<&User::active> == true) >> "Active Minor",
        Case(pred<&User::echo,0>(true) == true) >> "Active Minor",
        Case(__) >> "Inactive Minor"
    );
    bp(static_cast<int>(u1.name.size()), u1.name.data(), static_cast<int>(user_res.size()), user_res.data());
    
    // std::variant<int,double,float> var;
    // var = 12.f;
    // auto visited = visit(var); 
    // std::printf("value : %.*s\n", std::get<visited>(var);
    // -------------------------------------------------------------
    // 3. Bound Member Function Evaluation (External Instance)
    // -------------------------------------------------------------
    constexpr Validator validator{30};
    int score = 75;
    
    static_assert([&]{
        // constexpr int score = 75;
        return match(55) (
            Case(pred<&Validator::exceeds_threshold>(validator) == true) >> "Passed Validation",
            Case(__) >> "Failed Validation"
        ) == std::string_view{"Passed Validation"};}()
    );
    std::string_view val_res = match(score) (
        Case(pred<&Validator::exceeds_threshold>(validator) == true) >> "Passed Validation",
        Case(__) >> "Failed Validation"
    );
    std::printf("Score %d -> %.*s\n", score, static_cast<int>(val_res.size()), val_res.data());

    showcase_numeric_and_ranges(95);
    showcase_numeric_and_ranges(72);
    showcase_numeric_and_ranges(45);

    std::printf("\n=== 2. StaticLabel Hash matching ===\n");
    for (auto s : {"start","stop","pause","restart","reboot"}) {
        auto [command,response,cmd_hash] = hash_labels(s);
        std::printf("Command [\"%*s\"] (Hash: %zu) -> %.*s\n",static_cast<int>(command.size()), command.data(), cmd_hash, static_cast<int>(response.size()), response.data());
    }


    struct s {
        int i;
        constexpr s(int i) : i(i){}
        constexpr int get() const {
            return i;
        }
        constexpr int add(int s) const {
            return i + s;
        }
    };
    constexpr s test = 20;
    constexpr int num = 8;
    static_assert((0 < Var < 10 || Var >= 20) == num);
    static_assert(match(num) (
        Case(0 > Var || Var < 15) >> true,
        Case(__) >> false), "" );
    static_assert(match(num) (
        Case(0 < Var < 10) >> true,
        Case(__) >> false), "" );
    // constexpr int a = 0b1010;
    // static_assert(match(a) (
    //     Case(0b0100 | 0b0001) >> true,
    //     false), "" );
        
    match(test) (
        Case(pred<&s::i> == 20) >> []{
            std::printf("is 20");
        },
        Case(__) >> [&]() {
            std::printf("default%d\n", test.i);
        }
    );
    std::printf("\n");
    int num2 = 0;
    for (int i = 0 ;i < 5; ++i) {
        match(num2) (
            Case<"inRange">(20 <= Var <= 40) >> [&]{
                std::printf("is in range");
                num2 = 0;
            },
            Case<"outRange">(0 <= Var <= 20) >> [&] {
                ++num2;
                std::printf("increase%d\n", num2);
                if (num2 >= 15) {
                    num2 = 50;
                    return Goto<"any">;
                }
                return Goto<"outRange">;
            },
            Case<"any">(__) >> [&] {
                --num2;
                std::printf("decrease%d\n", num2);
                return (20 <= Var <= 40) == num2 ? Goto<"inRange"> : Goto<"any">;
            },
            Case(__) >> []{
                std::printf("is not range");
            }
        )();
    }

    int arrtest[] {1,2,3,4,5,6,7,8};
    for (int i : arrtest) {
        match(i) (
            Case<"eval">(1 <= Var <= 2 || Var > 4) >> Goto_v<"print">,
            Case<"print">(false) >> 
            [i]{
                std::printf("%d, ", i);
            },
            Case(__) >> false
        )();
    }
    std::printf("\n");
    return 1;
}
