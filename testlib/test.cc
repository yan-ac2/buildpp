#include <cstdio>
#include <string>
#include <iostream>
#include <charconv>
#include <functional>
#include <concepts>
#include <memory>
#include <variant>

using size_t = __SIZE_TYPE__;
template<typename T,T v>
struct integral_const{
    static constexpr T value = v;
    using value_type = T;
    using type = integral_const;
    constexpr operator value_type() const { return value; }
    constexpr value_type operator()() const { return value; }
};
template<bool T = true>  struct true_t : integral_const<bool, T> {};
template<bool T = false> struct false_t : integral_const<bool, T> {};
template<typename T>     struct isBool : false_t<> {};
template<>               struct isBool<bool> : true_t<> {};

template<typename T>     struct isPtr : false_t<> {};
template<typename T>     struct isPtr<T*> : true_t<> {};

template<typename T, typename U> struct is_same_t       {static constexpr bool value = false_t<>::value;};
template<typename T>             struct is_same_t<T, T> {static constexpr bool value = true_t<>::value;};

template<typename T> struct remove_ptr           { using type = T;};
template<typename T> struct remove_ptr<T*>       { using type = T;};
template<typename T> struct remove_ptr<T* const> { using type = T;};

template<typename F>                   struct isFn : false_t<> {};
template<typename F, typename... Args> struct isFn<F(Args...)> : true_t<> {};


template<typename F>                   struct isFn_Ptr : false_t<> {};
template<typename F,typename... Args>  struct isFn_Ptr<F(*)(Args...)> : true_t<> {};

static_assert(isFn<remove_ptr<int(*)()>::type>::value, "is fucntion");
//static_assert(is_bool<bool>::value, "is bool" );
static_assert(is_same_t<remove_ptr<int(*)()>::type,int()>::value, "is true");
//static_assert(is_fn<int>::value, "is fn");
int Itoa(ssize_t value, char* buf, size_t size);
void Ftoa(double value, char* buf, int precision);

struct char_trait
{
    using char_t = char;
    using int_t  = int;
    static constexpr const char_t num[] = "0123456789"; 
    static constexpr void assign(char_t& lhs, char_t rhs) {lhs = rhs;}
    static constexpr bool eq(char_t lhs, char_t rhs) {return lhs == rhs;}
    static constexpr bool lt(char_t lhs, char_t rhs) {return lhs < rhs;}

    static constexpr size_t len(const char_t* str) {
        size_t size = 0;
        for (;*str++ != '\0';size++){};
        return size;    
    };

    static char_t* copy(char_t* to, const char_t* src) {
        for (size_t i = 0; src[i] != '\0'; i++) { to[i] = src[i];}
        return to;
    }

    static constexpr int cmp(const char_t* lhs, const char_t* rhs, size_t n) {
        for (size_t i = 0; i < n; i++) {
            if (lt(lhs[i],rhs[i])) {return -1;}
            if (lt(lhs[i],rhs[i])) {return 1;}
        }
        return 0;
    }

    static constexpr const char_t* find(const char_t* src,size_t n ,const char_t& cmp) {
        for (size_t i = 0; i < n; i++) {
            if (eq(src[i],cmp)) {return &src[i];}
        };
        return nullptr;
    }

    static constexpr int_t eof() {return -1;}
};

template<typename T>
struct TempPtr {
    T* ptr = nullptr;
    TempPtr(T* other) : ptr(other) {}
    ~TempPtr() {ptr == nullptr;}
};

template<typename T>
class sPtr
{
    T* ptr;
    int* ref;

    constexpr void cleanup()
    {
        if (ref != nullptr) {
            (ref)--;
            if (ref == 0) {
                delete ptr;
                delete ref;
                ptr = nullptr;
                ref = nullptr;
                
            }
        }
    }
    public:
    
    explicit constexpr sPtr(T* p = nullptr) : ptr(p)
    {
        if (ptr) { ref = new int(1);}
        else { ref = nullptr; }
    }
    constexpr sPtr(const sPtr& other) : ptr(other.ptr), ref(other.ref) {
        if (ref) {(*ref)++;}
    }
    
    constexpr sPtr& operator=(const sPtr& other) {
        if (this != &other) cleanup();
        ptr = other.ptr;
        ref = other.ref;
        if (ref != nullptr) {
            (*ref)++;
        }
        return *this;
    }

    constexpr sPtr(sPtr&& other) noexcept : ptr(other.ptr), ref(other.ref) {
        other.ptr = nullptr;
        other.ref = nullptr;
    }
    constexpr sPtr& operator=(sPtr&& other) {
        if (this != other) {   
            cleanup();
            ptr = other.ptr;
            ref = other.ref;
            other.ptr = nullptr;
            other.ref = nullptr;
        }
        return *this;
    }
    constexpr T& operator*() {return *ptr;}
    constexpr T* operator->() {return ptr;}
    constexpr int use_count() { return ref ? *ref : 0; }
    constexpr T* get() { return ptr; }
    ~sPtr() { cleanup(); }
};

// class fn
// {
//     void(*_fn)();
//     public:
//     template<typename Fn> requires (isPtr<Fn>::value && isFn_Ptr<Fn>::value)
//     constexpr fn(Fn&& f) 
//     {
//         std::memcpy(&_fn,&f,8);
//     }
//     template<typename... Args>
//     constexpr fn& run(auto&& f, Args&&... args) {
//         auto fn = reinterpret_cast<decltype(f)>(_fn);
//         fn(std::forward<Args>(args)...);
//         return *this;
//     }
// };


int Itoa(ssize_t value, char* buf, size_t size) {
    if (buf == nullptr || size < 2) return -1;

    char* p = buf + size - 1; 
    *p = '\0'; // Set null terminator at the end

    size_t uvalue = (value < 0) ? -value : value;
    bool negative = (value < 0);

    // Process digits from right to left
    do {
        if (p <= buf) return -1; // Buffer too small
        *--p = char_trait::num[uvalue % 10];
        uvalue *= 0.1f;
    } while (uvalue > 0);

    if (negative) {
        if (p <= buf) return -1;
        *--p = '-';
    }

    // Shift the string to the front of the buffer
    int len = (buf + size - 1) - p;
    for (int i = 0; i <= len; i++) {
        buf[i] = p[i];
    }

    return len;
}



class string {
    public:
    constexpr string() {
        len = 0;
    }
    constexpr void isLarge()
    {
        if (len > sizeof(storage) - 1) {storage.large.isLarge = true;}
        else {};
    }
    constexpr string(const char* str) {
        len = char_trait::len(str);
        isLarge();
        if (storage.large.isLarge)
        {
            printf("str construct \n");
            storage.large.cap = len + 1;
            storage.large.str = new char[storage.large.cap]();
            char_trait::copy(storage.large.str,  str);
            storage.large.str[storage.large.cap] = '\0';
        } else
        {
            char_trait::copy(this->storage.str,str);
        }
    }
    constexpr string(const char* str,size_t len) : len(len) {
        isLarge();
        if (storage.large.isLarge) {
            printf("str construct2 \n");
            storage.large.cap = len + 1;
            storage.large.str = new char[storage.large.cap];
            char_trait::copy(this->storage.large.str,str);
            storage.large.str[storage.large.cap] = '\0';
        } else {
            char_trait::copy(this->storage.str,str);
        }
    }
    constexpr string(ssize_t value)  : len(Itoa(value, storage.str, sizeof(storage.str))) {}
    constexpr string(int value)     : len(Itoa(value, storage.str, sizeof(storage.str))) {}
    constexpr string(float value) {
        this->len = char_trait::len(storage.str);
        Ftoa(value, storage.str, 3);
    }
    constexpr string& append(const char* strin)
    {
        this->len += char_trait::len(strin);
        isLarge();
        if (storage.large.isLarge) {
            storage.large.str = new char[len];

        } 
        return *this;
    }
    string& operator=(const char* str)  {
        this->len = char_trait::len(str); 
        isLarge();
        if (storage.large.isLarge) {
            if (len > storage.large.cap)
            { 
                if (storage.large.str != nullptr) {
                    printf("add new notnull ");
                    delete[] storage.large.str;
                    storage.large.cap = len;
                    storage.large.str = new char[storage.large.cap]();
                }
                if (storage.large.str == nullptr)
                {
                    printf("add new ");
                    storage.large.cap = len;
                    storage.large.str = new char[storage.large.cap]();
                }
                char_trait::copy(this->storage.large.str,str);
                storage.large.str[len] = '\0'; 
            } else {
                char_trait::copy(this->storage.large.str,str);
                storage.large.str[len] = '\0'; 
            }
        } else { 
            char_trait::copy(this->storage.str,str); 
        }
        return *this;
    }
    string& operator=(size_t& value)    {
        this->len = Itoa(value,this->storage.str,sizeof(storage)); 
        return *this;
    }
    string& operator=(size_t&& value)   {
        this->len = Itoa(value,this->storage.str,sizeof(storage)); 
        return *this;
    }

    ~string(){
        if (storage.large.isLarge && storage.large.str != nullptr) {
            printf("delete str");
            delete [] storage.large.str;
        }
    }

    constexpr size_t size() const   { return len;}
    constexpr size_t cap()  const   { 
        if (storage.large.isLarge) return storage.large.cap;
        else return sizeof(storage.str);
    }
    constexpr const char* data() const  {
        if (storage.large.isLarge) {return storage.large.str;} 
        else return storage.str;
    }
    constexpr operator const char*() const { return storage.str;}
    private:
    union 
    {
        char str[24];
        struct {
            bool isLarge;
            char* str;
            size_t cap;
        }large;
    }storage;
    size_t len;
};

// class strView{
//     const char* _str;
//     size_t _len;
//     public:
//     constexpr strView(const char* str,size_t size) : _str(str), _len(size) {}
//     constexpr strView(const char* str) : _str(str),_len(0){ for (;str[_len] != '\n';_len++); }
//     constexpr strView(string sstr) : _str(sstr.data()), _len(sstr.size()) {}

//     constexpr operator const char*() const { return _str;}
//     constexpr operator string() const { return {_str,_len};};
//     constexpr size_t size() const { return _len;}
//     constexpr const char* data() const { return _str;}
//     constexpr bool empty()const {return _len == 0;}
// };

// inline struct implPrint
// {
//     constexpr implPrint& operator <<(const char* in) {
//         std::printf("%s",in);
//         return *this;
//     }
//     constexpr implPrint& operator <<(strView in) {
//         std::printf("%s",in.data());
//         return *this;
//     }
//     constexpr implPrint& operator <<(string in) {
//         std::printf("%s",in.data());
//         return *this;
//     }
//     constexpr implPrint& operator ,(const char* in) {
//         std::printf("%s",in);
//         return *this;
//     }
//     constexpr implPrint& operator ,(string in) {
//         std::printf("%s",in.data());
//         return *this;
//     }
//     constexpr implPrint& operator ,(std::string in) {
//         std::printf("%s",in.c_str());
//         return *this;
//     }
//     constexpr implPrint& operator ,(double in) {
//         std::printf("%f",in);
//         return *this;
//     }
//     constexpr void operator <<(implPrint& f) {f = *this;}
// }print;

void Ftoa(double value, char* buf, int precision) {
    char temp[16];

    // 1. Handle negative numbers
    if (value < 0) {
        *buf++ = '-';
        value = -value;
    }
    // 2. Extract integer part
    unsigned int ipart = static_cast<unsigned int>(value);
    temp[Itoa(ipart, temp, sizeof(temp))] = '.';
    int it = 0;
    for (;temp[it] != '.'; it++) {
        *buf++ = temp[it];
        temp[it]= 0;
    }
    *buf++ = temp[it];
    // 3. Extract fractional part
    float fpart = (value - static_cast<float>(ipart));
    it = 0;
    for (; it < precision; it++)
    {
        fpart *= 10.00005f;
        unsigned int f = (unsigned int)fpart;
        temp[it] = char_trait::num[f];
        fpart -= f;
    };
    temp[it] = '\0';
    for (int i = 0; i < precision + 1; i++) {
        if (temp[i] ==  '\0') {*buf++ = '\0'; break;}
        *buf++ = temp[i];
    }
}


template <typename T>
concept onlyStrConv = requires(T t) { { std::string_view(t) } -> std::same_as<std::string_view>; };
template <typename T>
concept Formattable = 
    onlyStrConv<T> || 
    std::integral<std::decay_t<T>> ||
    std::floating_point<std::decay_t<T>>;

template <typename... Args>
concept onlyStr = (Formattable<Args> && ...);

struct [[nodiscard]] fmt {
    std::string str;

    // 2. Format String Constructor: fmt("Value: {}, Status: {}", 42, "OK")
    constexpr fmt(std::string_view fmtStr) : str(fmtStr) {}
    template<onlyStr... Args>
    constexpr fmt(std::string_view fmtStr, Args&&... args) noexcept : str(fmtStr) {
        if constexpr (sizeof...(Args) > 0) {
            size_t lastPos = 0;
            pos argsPos[sizeof...(Args)];
            size_t posIdx {0};
            size_t pbegin {0};
            size_t pend {0};
            bool foundop = false;
            for (std::size_t idx {0};idx < fmtStr.size();++idx) {
                if (fmtStr[idx] == '{') {
                    pbegin = idx;
                    foundop = true;
                }
                if (fmtStr[idx] == '}' && foundop) {
                    pend = idx;
                    argsPos[posIdx] = {pbegin,pend + 1 - pbegin };
                    foundop = false;
                    ++posIdx;
                }
            }
            // for (pos& V : argsPos) { // Fixed loop condition
            //     const size_t pbegin = fmtStr.find('{');
            //     const size_t pend = fmtStr.find('}');
            //     if (pbegin != std::string_view::npos && pend != std::string_view::npos) {
            //         const size_t start = pbegin + offset;
            //         const size_t advance = pend + 1;
            //         // Length = pend - pbegin + 1 (e.g. "{}" is 1 - 0 + 1 = 2 chars)
            //         const size_t len = advance - pbegin;
            //         V = {start, len};
            //         fmtStr.remove_prefix(advance); // Advance past '}'
            //         offset += static_cast<std::ptrdiff_t>(fmtStr.size()) - static_cast<std::ptrdiff_t>(len);
            //     }
            // }
            lastPos = 0;
            std::ptrdiff_t offset = 0;
            ((appendArg(std::forward<Args>(args),offset,argsPos[lastPos]),++lastPos), ...);
        }
    }

    // Collapse multiple contiguous spaces into a single space
    constexpr auto clean() -> fmt& { 
        if (str.empty()) return *this;

        size_t writeIdx = 0;
        bool inSpace = false;

        for (size_t readIdx = 0; readIdx < str.size(); ++readIdx) {
            char c = str[readIdx];
            if (c == ' ') {
                if (!inSpace) {
                    str[writeIdx++] = c;
                    inSpace = true;
                }
            } else {
                str[writeIdx++] = c;
                inSpace = false;
            }
        }
        str.resize(writeIdx);
        return *this;
    }

    constexpr auto endl() noexcept -> fmt& { str.append("\n"); return *this; }

    constexpr auto sv()   const noexcept -> std::string_view { return {str}; }
    constexpr auto cstr() const noexcept -> const char* { return str.c_str(); }

    constexpr operator std::string_view() const noexcept { return sv(); }
    constexpr explicit operator const char*() const & noexcept { return cstr(); }
    constexpr explicit operator std::string() && noexcept { return std::move(str); }
    
    friend auto operator<<(std::ostream& os, const fmt& f) -> std::ostream& {
        return os << f.str;
    }

private:
    struct pos {
        size_t start;
        size_t len;
    };

    template<Formattable T>
    constexpr auto appendArg(T&& arg, std::ptrdiff_t& offset, const pos& Pos) noexcept -> void {
        using Raw = std::remove_cvref_t<T>;
        std::string_view argStr;
        // 1. Calculate shifted start position
        const size_t actualStart = static_cast<size_t>(static_cast<std::ptrdiff_t>(Pos.start) + offset);

        if constexpr (std::is_convertible_v<Raw, std::string_view>) {
            argStr = std::string_view(arg);
            // 2. Replace only the placeholder length (Pos.len)
            str.replace(actualStart, Pos.len, argStr);
            // 3. Accumulate delta into offset for the next replacement
            offset += static_cast<std::ptrdiff_t>(argStr.size()) - static_cast<std::ptrdiff_t>(Pos.len);
        } else if constexpr (std::integral<Raw> || std::floating_point<Raw>) {
            char digit[64];
            auto [ptr, ec] = std::to_chars(digit, digit + sizeof(digit), arg);
            argStr = std::string_view(digit, static_cast<size_t>(ptr - digit));
            str.replace(actualStart, Pos.len, argStr);
            offset += static_cast<std::ptrdiff_t>(argStr.size()) - static_cast<std::ptrdiff_t>(Pos.len);
        }

    }

    

};

struct strColors {
    enum colors {
        Not_color = 0,
        Black,     Bold_Black,     High_Black,
        Red,       Bold_Red,       High_Red,
        Green,     Bold_Green,     High_Green,
        Yellow,    Bold_Yellow,    High_Yellow,
        Blue,      Bold_Blue,      High_Blue,
        Purple,    Bold_Purple,    High_Purple,
        Cyan,      Bold_Cyan,      High_Cyan,
        White,     Bold_White,     High_White,
    };
    
    static constexpr auto getColor(colors color) noexcept -> std::string_view {
        switch (color) {
            case Not_color:    return "\033[0m";
            case Black:        return "\033[0;30m";
            case Red:          return "\033[0;31m";
            case Green:        return "\033[0;32m";
            case Yellow:       return "\033[0;33m";
            case Blue:         return "\033[0;34m";
            case Purple:       return "\033[0;35m";
            case Cyan:         return "\033[0;36m";
            case White:        return "\033[0;37m";
            case Bold_Black:   return "\033[1;30m";
            case Bold_Red:     return "\033[1;31m";
            case Bold_Green:   return "\033[1;32m";
            case Bold_Yellow:  return "\033[1;33m";
            case Bold_Blue:    return "\033[1;34m";
            case Bold_Purple:  return "\033[1;35m";
            case Bold_Cyan:    return "\033[1;36m";
            case Bold_White:   return "\033[1;37m";
            case High_Black:   return "\033[0;90m";
            case High_Red:     return "\033[0;91m";
            case High_Green:   return "\033[0;92m";
            case High_Yellow:  return "\033[0;93m";
            case High_Blue:    return "\033[0;94m";
            case High_Purple:  return "\033[0;95m";
            case High_Cyan:    return "\033[0;96m";
            case High_White:   return "\033[0;97m";
            default:           __builtin_unreachable();
        }
    }
};

constexpr auto addColors(std::string_view str,strColors::colors c) noexcept -> std::string {
    constexpr std::string_view notcolor = strColors::getColor(strColors::Not_color);
    const std::string_view color = strColors::getColor(c);
    const std::size_t len = str.size() + notcolor.size() + color.size();
    std::string temp;
    temp.reserve(len);
    for (auto& c : {color,str,notcolor}) {
        temp += c;
    }
    return temp;
}


void intconv(ssize_t i,char* buff) {
    const char* bit = "0123456789ABCDEF";
    buff[0] = '0';
    buff[1] = 'x';
    buff[10] = '\0';
    
    for (size_t j = 9; j >= 2; j--) {
        buff[j] = bit[i & 0xF];
        i >>= 4;
    }
};


// constexpr std::string fm {fmt("Hello {}",2)};
struct taggedPointer {
    size_t active{0};

    constexpr operator size_t() const {
        return active;
    }
};

template <int N,typename T>
struct taggedStorage {
    size_t active{0}; // Set active to true when initialized/used
    T stored{};

    taggedStorage& operator=(const T& rhs) {
        stored = rhs;
        active = N;
        return *this;
    }

    constexpr operator T() const {
        return stored;
    }
};

template<typename T>
inline constexpr size_t pack_size_v = 0;
template <template <typename...> class Container, typename... Ts>
inline constexpr std::size_t pack_size_v<Container<Ts...>> = sizeof...(Ts);
template <template <typename T, T...> class Container, typename T, T... Vs>
inline constexpr std::size_t pack_size_v<Container<T, Vs...>> = sizeof...(Vs);

// static constexpr auto p_size = pack_size<void>{};

template<typename Head,typename... Tails>
struct pack_holder {
    using type = Head;
    using next = pack_holder<Tails...>;
};

template<typename... T>
struct pack_holder<pack_holder<T...>> {
    using pack_t = pack_holder<T...>;
    using type   = pack_t::type;
    using next   = pack_t::next;
};

template<typename Head>
struct pack_holder<Head> {
    using type = Head;
    using next = Head;
};

template<typename... T>
inline constexpr auto pack_to_seq() {
    return sizeof...(T);
};
template<>
inline constexpr auto pack_to_seq<>() {
    return 0;
};
template<size_t I,typename Head,typename... T>
inline constexpr auto nth_element_impl() {
    if constexpr (I == 0) {
        return Head{};
    } else {
        return nth_element_impl<I - 1, T...>();
    }
};
template<typename Head>
struct class_pack_holder;
template<template <typename...> class Tuple,typename... T>
struct class_pack_holder<Tuple<T...>> {
    using type = pack_holder<T...>;
    template<size_t I>
    using nth_element_t = decltype(nth_element_impl<I,T...>());

};
template<size_t I,typename T>
using nth_element_t = typename class_pack_holder<T>::template nth_element_t<I>;
template<size_t I,typename... T>
using pack_nth_element_t = decltype(nth_element_impl<I, T...>());
// template <size_t I,size_t C,typename Tuple>
// inline constexpr decltype(auto) p = std::declval<Tuple>();
// template <size_t I,size_t C,template<typename...> typename Tup,typename... T>
// inline constexpr decltype(auto) p<I,C,Tup<T...>> = decltype(nth_element_impl<I, C, T...>()){};
// using 
template <size_t I,typename Holder> 
struct pack_element { 
    using type = typename pack_element<I - 1, typename pack_holder<Holder>::next>::type;
};
template <typename T> struct pack_element<0,T> { 
    using type = pack_holder<T>::type;
};
template <size_t I,typename... T>
using pack_element_t = typename pack_element<I, pack_holder<T...>>::type;
// template <size_t I,class Tuple>
// using tuple_element_t = typename pack_element<I, typename class_pack_holder<Tuple>::type>::type;

static_assert(std::is_same_v<std::string,pack_element<3, pack_holder<int,float,char,std::string>>::type>);
struct defaultState { constexpr defaultState() = default;};
template <size_t... Is> struct value_seq {};
template <size_t N, size_t... Is> struct make_value_seq_impl { using type = make_value_seq_impl<N - 1, N - 1, Is...>::type;};
template <size_t... Is> struct make_value_seq_impl<0, Is...> { using type = value_seq<Is...>; };
template <size_t N> using make_value_seq = typename make_value_seq_impl<N>::type;

template<size_t I, typename T, bool = __is_empty(T)> struct indexed_type;

template<size_t I, typename T>
struct indexed_type<I, T, true> : T {
    constexpr indexed_type() : T{} {}
    constexpr indexed_type(T&& i) : T(static_cast<T&&>(i)) {}
};

template<size_t I, typename T>
struct indexed_type<I, T, false> {
    T data;
    constexpr indexed_type() : data{} {}
    constexpr indexed_type(T&& i) : data(static_cast<T&&>(i)) {}
};

template <typename IndexSeq, typename... Ranges>
struct tupImpl;

template <typename... T, std::size_t... I>
struct tupImpl<value_seq<I...>, T...> : indexed_type<I, T>... {
    // Standard constructor (works for both literal and non-literal types at runtime)
    constexpr tupImpl() {}
    constexpr tupImpl(T&&... r) : indexed_type<I, T>(static_cast<T&&>(r))... {}
};

template <typename... T> 
struct tup {
    tupImpl<make_value_seq<sizeof...(T)>, T...> storage;
    static constexpr size_t tuple_size = sizeof...(T);
    
    using seq = make_value_seq<tuple_size>;

    constexpr tup() {}
    constexpr tup(T&&... r) : storage(static_cast<T&&>(r)...) {}
};

static_assert(std::is_same_v<int,std::tuple_element_t<0, std::tuple<int,defaultState>>>);

namespace std {
    template <typename... T>
    struct tuple_size<tup<T...>> : std::integral_constant<std::size_t, sizeof...(T)> {};

    template <std::size_t I, typename... T>
    struct tuple_element<I, tup<T...>> {
        using type = pack_element_t<I, pack_holder<T...>>;
    };
}

// 2. Fix and provide the lvalue reference getter overload for `auto&`
template<size_t I, typename... T> 
constexpr decltype(auto) get(tup<T...>& t) { 
    using elem_t = pack_element_t<I,T...>;
    if constexpr (__is_empty(elem_t)) {
        return static_cast<const indexed_type<I, elem_t, true>&>(t.storage);
    } else {
        return static_cast<const indexed_type<I, elem_t, false>&>(t.storage).data;
    }
}

// 3. Keep your existing const and rvalue overloads
template<size_t I, typename... T> 
constexpr decltype(auto) get(const tup<T...>& t) {
    using elem_t = pack_element_t<I,T...>;
    if constexpr (__is_empty(elem_t)) {
        return static_cast<const indexed_type<I, elem_t, true>&>(t.storage);
    } else {
        return static_cast<const indexed_type<I, elem_t, false>&>(t.storage).data;
    }
}
template<size_t I, typename... T> 
constexpr decltype(auto) get(tup<T...>&& t) {
    using elem_t = pack_element_t<I,T...>;
    if constexpr (__is_empty(elem_t)) {
        return static_cast<indexed_type<I, elem_t, true>&&>(static_cast<tup<T...>&&>(t).storage);
    } else {
        return static_cast<indexed_type<I, elem_t, false>&&>(static_cast<tup<T...>&&>(t).storage).data;
    } 
}

struct keyData {
    // static constexpr unsigned char value = V;
    bool isDown = false;
    bool wasDown = false;
    bool changed = false;

    using invoke = void(*)(void*,bool);
    invoke action = nullptr; 
    void* ptr = nullptr;
    
    template<typename F>
    constexpr void setFn(F&& inFN) {
        using decay = std::decay_t<F>;
        static_assert(sizeof(decay) <= 24, "Callable too large for in-place buffer");
        static_assert(alignof(decay) <= alignof(std::max_align_t), "Alignment mismatch");
        ptr = new (buffer) decay(std::forward<F>(inFN));
        
        action = [](void* ptr,bool destroy) -> void {
            if (destroy) {
                return static_cast<decay*>(ptr)->~decay();
            }
            return (*static_cast<decay*>(ptr))();
        };
    }
    ~keyData() {
        if(action) {
            action(ptr,true);
        }
    }
    void operator ()() {
        return action(ptr,false);
    }
    constexpr void update(bool update) {
        isDown = update; 
        changed = (isDown != wasDown);
        wasDown = isDown;
    }
    alignas(std::max_align_t) char buffer[24];
};
template <auto V>
struct comptime {
    constexpr operator decltype(V)() {
        return V;
    }
};
template <auto V>
inline constexpr decltype(V) comptime_v = V;

    // Base helper for non-member argument traits
    template <typename Ret, typename... Args>
    struct function_traits_base {
        using return_type     = Ret;
        using args_tuple      = std::tuple<Args...>;
        using args_tuple_temp = std::tuple<std::decay_t<Args>...>; // Value types to prevent dangling refs
        using args_tuple_ptr  = std::tuple<std::add_pointer_t<std::decay_t<Args>>...>;
        using Idx_seq         = std::make_index_sequence<sizeof...(Args)>;

        static constexpr size_t argc = sizeof...(Args);

        template <size_t N>
        using arg_type = std::tuple_element_t<N, args_tuple>;
    };

    // 1. Correct Primary Template (Single parameter T)
    template <typename T, typename = void>
    struct function_traits_impl : function_traits_base<T> {
        static constexpr bool is_function          = false;
        static constexpr bool is_member_function   = false;
        static constexpr bool is_noexcept          = false;
    };
    #define DEFINE_FUNCTION_TRAITS(ACCESSOR,QUALIFIERS,NOEXCEPT_VAL) \
    template <typename Ret, typename... Args>                \
    struct function_traits_impl<Ret ACCESSOR (Args...) QUALIFIERS>\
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
    struct function_traits_impl<Ret (Class::*)(Args...) QUALIFIERS>                              \
        : function_traits_base<Ret, Args...> {                                              \
        using class_type = Class;                                                           \
        using fn_type    = Ret (Class::*)(Args...) QUALIFIERS;                              \
        using args_tuple_class_temp = std::tuple<Class*, std::decay_t<Args>...>;                      \
        static constexpr bool is_function        = true;                                   \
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
    struct function_traits {
        using type = function_traits_impl<T>;
    };

    template <typename T>
    struct function_traits<T, std::void_t<decltype(&std::remove_cvref_t<T>::operator())>> {
        using type = typename function_traits<decltype(&std::remove_cvref_t<T>::operator())>::type;
    };

    template <typename T>
    using function_traits_t = typename function_traits<std::remove_cvref_t<T>>::type;

// template<class Fn_t,class Args_t,class Is>
// struct fucntion_storage;
// template<class Fn_t,template <class...>class Tup,template <class IT,IT...>class Is,class... Args_t,size_t... I>
// struct fucntion_storage<Fn_t,Tup<Args_t...>,Is<size_t,I...>> {
//     Fn_t fn;
//     Tup<Args_t...> args_t;
//     constexpr fucntion_storage(Fn_t&& fn,Args_t&&... args) : fn(fn) , args_t{args...} {}
//     constexpr auto operator()() {
//         return (fn)(std::get<I>(args_t)...);
//     }
//     constexpr auto operator()() const {
//         return (fn)(std::get<I>(args_t)...);
//     }
// };
// template<class T>
// static constexpr decltype(auto) as (void* ptr) noexcept {
//     return 
//     std::launder(static_cast<T>(ptr));
// };
// template<class T>
// static constexpr decltype(auto) as (const void* ptr) noexcept {
//     return std::launder(static_cast<T>(ptr));
// };

template<class T>
struct offset_pointer {
    T* off {nullptr};

    constexpr offset_pointer operator += (std::size_t s) {
        offset_pointer temp {off}; off += s;
        return temp;
    }
    template <class Ret>
    constexpr Ret& get() {
        void* temp {off}; off += sizeof(Ret);
        return *static_cast<Ret*>(temp);
    }
    
    constexpr operator void*() {
        return off;
    }
    template<class To>
    constexpr operator To*() {
        return static_cast<To*>(static_cast<void*>(off));
    }
};
template<class Fn>
struct make_args;
template<class Ret ,class... Args>
struct make_args<Ret(*)(Args...) noexcept> {
    template<class Argss>
    using Args_helper = std::conditional_t< std::is_pointer_v<Argss>, Argss , std::conditional_t<std::is_lvalue_reference_v<Argss>, Argss ,Argss&&>>;
    using Args_t = std::tuple<Args...>;
    Args_t* tup;
    constexpr make_args (void* b,Args&&... a) : 
    tup(std::construct_at(static_cast<Args_t*>(b), std::forward<decltype(a)>(a)...))
    {

    }

};
template<class Fn>
struct caller;
template <class Fn> requires (std::is_class_v<Fn>)
struct caller<Fn> {
    using traits = function_traits_t<Fn>;
    Fn fn;
    traits::args_tuple const args;
    template<class... Args> requires (std::constructible_from<typename traits::args_tuple,Args...>)
    constexpr caller (Fn&& f,Args&&... a) : fn(f) , args(std::forward<decltype(a)>(a)...) {}
    constexpr auto operator()() {
        auto&& [...a] = args;
        return (fn)(std::forward<decltype(a)>(a)...);
    };
};
template<class Ret,class... Args>
struct caller <Ret(&)(Args...)> {
     
    Ret(&fn)(Args...);
    std::tuple<Args...> const args;
    template <class... T> requires (std::constructible_from<std::tuple<Args...>,Args...>)
    constexpr caller (auto &&f,T&&... a) : fn(f) , args(std::forward<decltype(a)>(a)...) {}
    constexpr auto operator()() {
        auto&& [...a] = args;
        return (fn)(std::forward<decltype(a)>(a)...);
    };
};
template<class Ret,class... Args>
struct caller <Ret(&)(Args...) noexcept> {
     
    Ret(&fn)(Args...) noexcept;
    std::tuple<Args...> const args;
    template <class... T> requires (std::constructible_from<std::tuple<Args...>,Args...>)
    constexpr caller (auto&& f,T&&... a) : fn(f) , args(std::forward<decltype(a)>(a)...) {}
    constexpr auto operator()() {
        auto&& [...a] = args;
        return (fn)(std::forward<decltype(a)>(a)...);
    };
};


template <typename Ret>
struct task {
    // using invoke_t = Ret(*)(void*) noexcept;
    using invoke_t = Ret(*)(void*) noexcept;
    using invoke_ct = Ret(*)(const void*) noexcept;
    using destroy_t = void(*)(std::byte*) noexcept;
    
    union i {
        invoke_t m;
        invoke_ct c;
        // constexpr Ret operator ()(void* ptr) noexcept { return (m)(ptr);}
        // constexpr Ret operator ()(const void* ptr) const noexcept { return (c)(ptr);}
        constexpr void operator =(invoke_t&& ptr) noexcept { *this = i{ptr};}
        constexpr void operator =(invoke_ct&& ptr) const noexcept { *this = i{ptr};}
    } ;
    i invoker;
    destroy_t destructor;
    using storage_t = std::byte[64 - (sizeof(destructor) + sizeof(invoker))];
    alignas(std::max_align_t) storage_t buffer;

    template<class Fn_s,class Args>
    static constexpr Ret invoke_fn (void* ptr) noexcept {
        offset_pointer<std::byte> off {static_cast<std::byte*>(ptr)};
        // Fn_s* fn_ptr = static_cast<Fn_s*>(off += sizeof(Fn_s));
        // Args* args = static_cast<Args*>(off);
        return [fn_ptr = static_cast<Fn_s*>(off += sizeof(Fn_s)), args = static_cast<Args*>(off)]<std::size_t... I>(std::index_sequence<I...>) {
            return (*fn_ptr)(std::forward<std::tuple_element_t<I,Args>>(std::get<I>(*args))...);
        }(std::make_index_sequence<std::tuple_size_v<Args>>{});
        
    };
    template<class Fn_s,class Args>
    static constexpr Ret invoke_fn (const void* ptr) noexcept {
        offset_pointer<const std::byte> off {static_cast<const std::byte*>(ptr)};
        auto fn_ptr = static_cast<Fn_s*>(off += sizeof(Fn_s));
        auto args = static_cast<Args*>(off);
        return [&]<std::size_t... I>(std::tuple<std::tuple_element_t<I,Args>...>& args) {
            return (*fn_ptr)(std::forward<std::tuple_element_t<I,Args>>(std::get<I>(args))...);
    
        }(args);
    };
    template<class Fn_s>
    static constexpr Ret invoke_fn (void* ptr) noexcept {
        offset_pointer<std::byte> off {static_cast<std::byte*>(ptr)};
        Fn_s* fn_ptr = static_cast<Fn_s*>(off += sizeof(Fn_s));
        return (*fn_ptr)();
    };
    template<class Fn_s>
    static constexpr Ret invoke_fn (const void* ptr) noexcept {
        offset_pointer<const std::byte> off {static_cast<const std::byte*>(ptr)};
        auto fn_ptr = static_cast<Fn_s*>(off += sizeof(Fn_s));
        return (*fn_ptr)();
    };
    template<class Fn_T,class Args>
    static inline constexpr void destroy (std::byte* ptr) noexcept {
        std::destroy_at(static_cast<Fn_T*>(static_cast<void*>(ptr)));
        std::destroy_at(static_cast<Args*>(static_cast<void*>(ptr + sizeof(Fn_T))));
    };
    template<class Fn_T>
    static inline constexpr void destroy (std::byte* ptr) noexcept {
        std::destroy_at(static_cast<Fn_T*>(static_cast<void*>(ptr)));
        // std::destroy_at(static_cast<Args*>(static_cast<void*>(ptr + sizeof(Fn_T))));
    };

    
    // template<class Fn,class... Args,class Fn_t = std::decay_t<Fn>,class Args_t = std::tuple<Args...> > 
    // constexpr task(Fn&& fn,Args&&... args) noexcept 
    // requires(std::is_same_v<decltype(std::declval<Fn>()(std::declval<Args>()...)), Ret>)
    // : invoker(static_cast<std::conditional_t<std::is_const_v<Fn_t>, invoke_ct, invoke_t>>(invoke_fn<Fn_t,Args_t>)),
    // destructor(destroy<Fn_t,Args_t>)
    // {
    //     static_assert(sizeof(Fn_t) + sizeof(Args_t) <= sizeof(storage_t), "Callable too large for in-place buffer");
    //     static_assert(alignof(Fn_t) <= alignof(std::max_align_t), "Alignment mismatch");
    //     // invoker = ;
    //     // destructor = ;
    //     Fn_t* ptr = static_cast<Fn_t*>(static_cast<void*>(&buffer[0]));
    //     Args_t* ArgsPtr = static_cast<Args_t*>(static_cast<void*>(&buffer[sizeof(Fn_t)]));
    //     // ptr = std::forward<decltype(fn)>(fn);
    //     std::construct_at(ptr,std::forward<decltype(fn)>(fn));
    //     // make_args<Fn_t>(static_cast<void*>(buffer + sizeof(Fn_t)),std::forward<decltype(args)>(args)...);
    //     std::construct_at(ArgsPtr,std::forward<decltype(args)>(args)...);
    // }
    template<class Fn,class... Args> 
    constexpr task(Fn&& fn,Args&&... args) noexcept 
    requires(std::is_same_v<decltype(std::declval<Fn>()(std::declval<Args>()...)), Ret>)
    : invoker(static_cast<std::conditional_t<std::is_const_v<Fn>, invoke_ct, invoke_t>>(invoke_fn<caller<Fn>>)),
    destructor(destroy<caller<Fn>>)
    {
        using Fn_t = caller<Fn>;
        static_assert(sizeof(Fn_t) <= sizeof(storage_t), "Callable too large for in-place buffer");
        static_assert(alignof(Fn_t) <= alignof(std::max_align_t), "Alignment mismatch");
        // invoker = ;
        // destructor = ;
        Fn_t* ptr = static_cast<Fn_t*>(static_cast<void*>(&buffer[0]));
        // Args_t* ArgsPtr = static_cast<Args_t*>(static_cast<void*>(&buffer[sizeof(Fn_t)]));
        // ptr = std::forward<decltype(fn)>(fn);
        std::construct_at(ptr,std::forward<decltype(fn)>(fn),std::forward<decltype(args)>(args)...);
        // make_args<Fn_t>(static_cast<void*>(buffer + sizeof(Fn_t)),std::forward<decltype(args)>(args)...);
        // std::construct_at(ArgsPtr,std::forward<decltype(args)>(args)...);
    }
    constexpr ~task() noexcept {
        (destructor)(buffer);
    }
    constexpr Ret run() const {
        return invoker.c(static_cast<const void*>(buffer)); 
    }
    constexpr Ret run() {
        return invoker.m(static_cast<void*>(buffer)); 
    }

};


struct test2 {
    int i;
    constexpr ~test2() {
        if(i) std::cout << "destroy test2\n";
    }
};

constexpr int test3 (int v,test2 v2) noexcept {
    return v + v2.i;
}
int main() {
    // auto b = binder<test3,0,1>{1,{2}};
    test2 s{2};
    // int sss = 2;
    const task<int> fnc[] {
        {test3,2,s},
        {test3,1,s},
        // {[t = test2{1}](int i,test2 i2){return i + i2.i + t.i;},3,s}
    };
    // static_assert(sizeof(fnc) == 64 * 3);
    auto v = fnc[0].run();
    auto v2 = fnc[1].run();
    std::cout << v << "\n";
    std::cout << fnc[0].run() << "\n";
    std::cout << v2 << "\n";
    // std::cout << fnc[2].run() << "\n";
    // std::cout << fnc[2].run() << "\n";
    // std::cout << fnc[2].run() << "\n";
    // constexpr test5 s;
    static_assert(std::is_same_v<int, nth_element_t<1, tup<int,int,float>>>);
    // static_assert((s | p_size) == 3);
    auto tt = tup{1,1.2f};
    auto&& [sb, a] = tt;
    static_assert(pack_size_v<decltype(std::make_index_sequence<8>{})> == 8);
    // sb += 100;
    union TaggedUnion {
        
        size_t active{0};
        taggedStorage<0,int> storage1;
        taggedStorage<1,float> storage2;
        taggedStorage<2,std::string> storage3;

        TaggedUnion() {}
        ~TaggedUnion() {}
    } u;
    struct another {};
    union test2 {
        struct ss : another {};
        
    };
    // Activate and write to storage1
    u.storage2 = 42.f;
    char buf[12];
    intconv(u.storage2, buf);
    // Standard-layout types sharing a common initial sequence allow reading 'active'
    auto is_active = u.active; 
    std::cout << "Hex: " << buf << "\n"; // Output: true
    std::cout << "Active: " << is_active << "\n"; // Output: true
    std::cout << "Value: " << u.storage2 << "\n";  // Output: 42
    std::cout << "Value: " << sb << "\n";  // Output: 42
    // std::cout << "Value: " << get<0>(s) << "\n";  // Output: 42
    // std::cout << "Value: " << a << "\n";  // Output: 42
    u.storage1 = 10;
    is_active = u.active; 
    std::cout << "Active: " << is_active << "\n"; // Output: true
    std::cout << "Value: " << u.storage1 << "\n";  // Output: 42
}

// int main ()
// {
//     union {
//         taggedPointer ptr;
//         taggedStorage<int> storage1;
//         taggedStorage<float> storage2;
//     };

//     storage1 = 1;
//     unsigned int ssw = ptr;
//     std::cout << ssw;
//     // sPtr<int> sptr(new int(5));
//     // const char* test1 = "53412.23123";
//     // const char* test2 = test1;
//     // float test = 53412.23123;
//     // for (int i = 0; i < 10; i++) {
//     //     printf("printf %f %llu \n",test, char_trait::len(test2));
//     //     std::cout << addColors( "convert ",strColors::Red) << test << "\n";
//     //     test *= 2.0f;
//     // }
//     // // int te = 0x0003E174;
//     // // print << "convert ", te,"\n";
//     // // fn f(&test);
//     // print << *sptr," sizeof ptr ", sizeof(sptr), "\n";
//     // print << "use count ", sptr.use_count(),"\n";
//     // int i = *sptr;
//     // string test3;
//     // test3 = "use count 2 asdasdasdasdasdasdasd "; 
//     // print << test3 , sptr.use_count(),"\n";
//     // print << i,"\n";
//     // *sptr = 10; 
//     // sPtr<int> sptr2 = sptr;
//     // print <<"use count 3 ", sptr.use_count(),"\n";
//     // print << *sptr2," ",sptr2.use_count(),"\n";
//     // int s = *sptr;
//     // print <<"use count 4 ", sptr.use_count(),"\n";
//     // print << s,"\n";
//     return 0;
// }