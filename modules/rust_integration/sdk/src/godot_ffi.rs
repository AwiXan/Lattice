#![allow(dead_code)]
#![allow(non_camel_case_types)]
#![allow(non_snake_case)]
#![allow(irrefutable_let_patterns)]

use std::cell::UnsafeCell;
use std::collections::HashMap;
use std::ffi::{c_char, c_void};
use std::hash::{BuildHasher, Hasher};
use std::ops::{Deref, DerefMut};
use std::sync::atomic::{AtomicBool, AtomicPtr, AtomicU64, AtomicU8, Ordering};
pub use std::sync::{Condvar, LazyLock, Mutex, OnceLock, RwLock};

#[derive(Clone, Copy, Default)]
pub struct FxBuildHasher;

pub struct FxHasher {
    hash: u64,
}

impl Default for FxHasher {
    #[inline]
    fn default() -> Self {
        Self { hash: 0 }
    }
}

impl FxHasher {
    const K: u64 = 0x517cc1b727220a95;

    #[inline]
    fn add_to_hash(&mut self, i: u64) {
        self.hash = self.hash.rotate_left(5).bitxor_u64(i).wrapping_mul(Self::K);
    }
}

trait BitXorU64 {
    fn bitxor_u64(self, rhs: u64) -> u64;
}

impl BitXorU64 for u64 {
    #[inline(always)]
    fn bitxor_u64(self, rhs: u64) -> u64 {
        self ^ rhs
    }
}

impl Hasher for FxHasher {
    #[inline]
    fn finish(&self) -> u64 {
        self.hash
    }

    #[inline]
    fn write(&mut self, mut bytes: &[u8]) {
        while bytes.len() >= 8 {
            let chunk = u64::from_ne_bytes(bytes[..8].try_into().unwrap());
            self.add_to_hash(chunk);
            bytes = &bytes[8..];
        }
        if bytes.len() >= 4 {
            let chunk = u32::from_ne_bytes(bytes[..4].try_into().unwrap()) as u64;
            self.add_to_hash(chunk);
            bytes = &bytes[4..];
        }
        if bytes.len() >= 2 {
            let chunk = u16::from_ne_bytes(bytes[..2].try_into().unwrap()) as u64;
            self.add_to_hash(chunk);
            bytes = &bytes[2..];
        }
        if !bytes.is_empty() {
            self.add_to_hash(bytes[0] as u64);
        }
    }

    #[inline]
    fn write_usize(&mut self, i: usize) {
        self.add_to_hash(i as u64);
    }

    #[inline]
    fn write_u64(&mut self, i: u64) {
        self.add_to_hash(i);
    }

    #[inline]
    fn write_i64(&mut self, i: i64) {
        self.add_to_hash(i as u64);
    }

    #[inline]
    fn write_u32(&mut self, i: u32) {
        self.add_to_hash(i as u64);
    }
}

impl BuildHasher for FxBuildHasher {
    type Hasher = FxHasher;

    #[inline]
    fn build_hasher(&self) -> Self::Hasher {
        FxHasher::default()
    }
}

pub type FxHashMap<K, V> = HashMap<K, V, FxBuildHasher>;

// GDExtension C-ABI Native Registration Bridge for Godot Engine


pub type GDExtensionBool = u8;
pub type GDExtensionInt = i64;
pub type GDExtensionObjectPtr = *mut c_void;
pub type GDExtensionClassInstancePtr = *mut c_void;
pub type GDExtensionClassLibraryPtr = *mut c_void;
pub type GDExtensionConstStringNamePtr = *const c_void;
pub type GDExtensionUninitializedStringNamePtr = *mut c_void;
pub type GDExtensionConstStringPtr = *const c_void;
pub type GDExtensionConstVariantPtr = *const c_void;
pub type GDExtensionVariantPtr = *mut c_void;
pub type GDExtensionTypePtr = *mut c_void;
pub type GDExtensionConstTypePtr = *const c_void;

pub const GDEXTENSION_VARIANT_TYPE_NIL: u32 = 0;
pub const GDEXTENSION_VARIANT_TYPE_BOOL: u32 = 1;
pub const GDEXTENSION_VARIANT_TYPE_INT: u32 = 2;
pub const GDEXTENSION_VARIANT_TYPE_FLOAT: u32 = 3;
pub const GDEXTENSION_VARIANT_TYPE_STRING: u32 = 4;
pub const GDEXTENSION_VARIANT_TYPE_VECTOR2: u32 = 5;
pub const GDEXTENSION_VARIANT_TYPE_VECTOR3: u32 = 9;
pub const GDEXTENSION_VARIANT_TYPE_BASIS: u32 = 17;
pub const GDEXTENSION_VARIANT_TYPE_TRANSFORM3D: u32 = 18;
pub const GDEXTENSION_VARIANT_TYPE_STRING_NAME: u32 = 21;
pub const GDEXTENSION_VARIANT_TYPE_NODE_PATH: u32 = 22;
pub const GDEXTENSION_VARIANT_TYPE_OBJECT: u32 = 24;
pub const GDEXTENSION_VARIANT_TYPE_DICTIONARY: u32 = 27;
pub const GDEXTENSION_VARIANT_TYPE_ARRAY: u32 = 28;
pub const GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY: u32 = 29;
pub const GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY: u32 = 30;
pub const GDEXTENSION_VARIANT_TYPE_PACKED_INT64_ARRAY: u32 = 31;
pub const GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT32_ARRAY: u32 = 32;
pub const GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT64_ARRAY: u32 = 33;
pub const GDEXTENSION_VARIANT_TYPE_PACKED_STRING_ARRAY: u32 = 34;
pub const GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR2_ARRAY: u32 = 35;
pub const GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR3_ARRAY: u32 = 36;
pub const GDEXTENSION_VARIANT_TYPE_PACKED_COLOR_ARRAY: u32 = 37;
pub const GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR4_ARRAY: u32 = 38;
pub const GDEXTENSION_VARIANT_TYPE_MAX: usize = 39;

pub const GDEXTENSION_METHOD_FLAG_NORMAL: u32 = 1;
pub const GDEXTENSION_METHOD_FLAG_VIRTUAL: u32 = 8;
pub const GDEXTENSION_METHOD_FLAG_STATIC: u32 = 32;
pub const GDEXTENSION_CALL_OK: u32 = 0;

pub const PROPERTY_HINT_NONE: u32 = 0;
pub const PROPERTY_HINT_RANGE: u32 = 1;
pub const PROPERTY_HINT_ENUM: u32 = 2;
pub const PROPERTY_HINT_ENUM_SUGGESTION: u32 = 3;
pub const PROPERTY_HINT_EXP_EASING: u32 = 4;
pub const PROPERTY_HINT_LINK: u32 = 5;
pub const PROPERTY_HINT_FLAGS: u32 = 6;
pub const PROPERTY_HINT_LAYERS_2D_RENDER: u32 = 7;
pub const PROPERTY_HINT_LAYERS_2D_PHYSICS: u32 = 8;
pub const PROPERTY_HINT_LAYERS_2D_NAVIGATION: u32 = 9;
pub const PROPERTY_HINT_LAYERS_3D_RENDER: u32 = 10;
pub const PROPERTY_HINT_LAYERS_3D_PHYSICS: u32 = 11;
pub const PROPERTY_HINT_LAYERS_3D_NAVIGATION: u32 = 12;
pub const PROPERTY_HINT_FILE: u32 = 13;
pub const PROPERTY_HINT_DIR: u32 = 14;
pub const PROPERTY_HINT_GLOBAL_FILE: u32 = 15;
pub const PROPERTY_HINT_GLOBAL_DIR: u32 = 16;
pub const PROPERTY_HINT_RESOURCE_TYPE: u32 = 17;
pub const PROPERTY_HINT_MULTILINE_TEXT: u32 = 18;
pub const PROPERTY_HINT_EXPRESSION: u32 = 19;
pub const PROPERTY_HINT_PLACEHOLDER_TEXT: u32 = 20;
pub const PROPERTY_HINT_COLOR_NO_ALPHA: u32 = 21;
pub const PROPERTY_HINT_OBJECT_ID: u32 = 22;
pub const PROPERTY_HINT_TYPE_STRING: u32 = 23;
pub const PROPERTY_HINT_NODE_PATH_TO_EDITED_NODE: u32 = 24;
pub const PROPERTY_HINT_OBJECT_TOO_BIG: u32 = 25;
pub const PROPERTY_HINT_NODE_PATH_VALID_TYPES: u32 = 26;
pub const PROPERTY_HINT_SAVE_FILE: u32 = 27;
pub const PROPERTY_HINT_GLOBAL_SAVE_FILE: u32 = 28;
pub const PROPERTY_HINT_INT_IS_OBJECT_ID: u32 = 29;
pub const PROPERTY_HINT_INT_IS_POINTER: u32 = 30;
pub const PROPERTY_HINT_ARRAY_TYPE: u32 = 31;
pub const PROPERTY_HINT_LOCALE_ID: u32 = 32;
pub const PROPERTY_HINT_LOCALIZABLE_STRING: u32 = 33;
pub const PROPERTY_HINT_NODE_TYPE: u32 = 34;
pub const PROPERTY_HINT_HIDE_QUATERNION_EDIT: u32 = 35;
pub const PROPERTY_HINT_PASSWORD: u32 = 36;
pub const PROPERTY_HINT_LAYERS_AVOIDANCE: u32 = 37;
pub const PROPERTY_HINT_DICTIONARY_TYPE: u32 = 38;
pub const PROPERTY_HINT_TOOL_BUTTON: u32 = 39;
pub const PROPERTY_HINT_ONESHOT: u32 = 40;

pub const PROPERTY_USAGE_NONE: u32 = 0;
pub const PROPERTY_USAGE_STORAGE: u32 = 2;
pub const PROPERTY_USAGE_EDITOR: u32 = 4;
pub const PROPERTY_USAGE_INTERNAL: u32 = 8;
pub const PROPERTY_USAGE_GROUP: u32 = 64;
pub const PROPERTY_USAGE_CATEGORY: u32 = 128;
pub const PROPERTY_USAGE_SUBGROUP: u32 = 256;
pub const PROPERTY_USAGE_SCRIPT_VARIABLE: u32 = 4096;
pub const PROPERTY_USAGE_READ_ONLY: u32 = 268435456;
pub const PROPERTY_USAGE_DEFAULT: u32 = 6;

static EMPTY_STRING_NAME: usize = 0;
static EMPTY_STRING: usize = 0;

#[repr(C)]
#[derive(Copy, Clone, PartialEq, Eq)]
pub enum GDExtensionInitializationLevel {
    Core = 0,
    Servers = 1,
    Scene = 2,
    Editor = 3,
}

#[repr(C)]
pub struct GDExtensionInitialization {
    pub minimum_initialization_level: GDExtensionInitializationLevel,
    pub userdata: *mut c_void,
    pub initialize: Option<unsafe extern "C" fn(userdata: *mut c_void, p_level: GDExtensionInitializationLevel)>,
    pub deinitialize: Option<unsafe extern "C" fn(userdata: *mut c_void, p_level: GDExtensionInitializationLevel)>,
}

pub type GDExtensionInterfaceGetProcAddress = Option<unsafe extern "C" fn(p_function_name: *const c_char) -> *mut c_void>;

#[repr(C)]
pub struct GDExtensionClassCreationInfo6 {
    pub is_virtual: GDExtensionBool,
    pub is_abstract: GDExtensionBool,
    pub is_exposed: GDExtensionBool,
    pub is_runtime: GDExtensionBool,
    pub icon_path: GDExtensionConstStringPtr,
    pub set_func: Option<unsafe extern "C" fn(instance: GDExtensionClassInstancePtr, name: GDExtensionConstStringNamePtr, value: GDExtensionConstVariantPtr) -> GDExtensionBool>,
    pub get_func: Option<unsafe extern "C" fn(instance: GDExtensionClassInstancePtr, name: GDExtensionConstStringNamePtr, ret: GDExtensionVariantPtr) -> GDExtensionBool>,
    pub get_property_list_func: Option<unsafe extern "C" fn(instance: GDExtensionClassInstancePtr, count: *mut u32) -> *const c_void>,
    pub free_property_list_func: Option<unsafe extern "C" fn(instance: GDExtensionClassInstancePtr, list: *const c_void, count: u32)>,
    pub property_can_revert_func: Option<unsafe extern "C" fn(instance: GDExtensionClassInstancePtr, name: GDExtensionConstStringNamePtr) -> GDExtensionBool>,
    pub property_get_revert_func: Option<unsafe extern "C" fn(instance: GDExtensionClassInstancePtr, name: GDExtensionConstStringNamePtr, ret: GDExtensionVariantPtr) -> GDExtensionBool>,
    pub validate_property_func: Option<unsafe extern "C" fn(instance: GDExtensionClassInstancePtr, prop: *mut c_void) -> GDExtensionBool>,
    pub notification_func: Option<unsafe extern "C" fn(instance: GDExtensionClassInstancePtr, what: i32, reversed: GDExtensionBool)>,
    pub to_string_func: Option<unsafe extern "C" fn(instance: GDExtensionClassInstancePtr, is_valid: *mut GDExtensionBool, out: *mut c_void)>,
    pub reference_func: Option<unsafe extern "C" fn(instance: GDExtensionClassInstancePtr)>,
    pub unreference_func: Option<unsafe extern "C" fn(instance: GDExtensionClassInstancePtr)>,
    pub create_instance_func: Option<unsafe extern "C" fn(class_userdata: *mut c_void, notify_postinitialize: GDExtensionBool) -> GDExtensionObjectPtr>,
    pub free_instance_func: Option<unsafe extern "C" fn(class_userdata: *mut c_void, instance: GDExtensionClassInstancePtr)>,
    pub recreate_instance_func: Option<unsafe extern "C" fn(class_userdata: *mut c_void, object: GDExtensionObjectPtr) -> GDExtensionClassInstancePtr>,
    pub get_virtual_func: Option<unsafe extern "C" fn(class_userdata: *mut c_void, name: GDExtensionConstStringNamePtr, hash: u32) -> *mut c_void>,
    pub get_virtual_call_data_func: Option<unsafe extern "C" fn(class_userdata: *mut c_void, name: GDExtensionConstStringNamePtr, hash: u32) -> *mut c_void>,
    pub call_virtual_with_data_func: Option<unsafe extern "C" fn(instance: GDExtensionClassInstancePtr, name: GDExtensionConstStringNamePtr, data: *mut c_void, args: *const GDExtensionConstVariantPtr, ret: GDExtensionVariantPtr)>,
    pub class_userdata: *mut c_void,
}

#[repr(C)]
pub struct GDExtensionPropertyInfo {
    pub r#type: u32,
    pub name: GDExtensionStringNamePtr,
    pub class_name: GDExtensionStringNamePtr,
    pub hint: u32,
    pub hint_string: GDExtensionStringPtr,
    pub usage: u32,
}

pub type GDExtensionStringNamePtr = *mut c_void;
pub type GDExtensionStringPtr = *mut c_void;

#[repr(C)]
pub struct GDExtensionCallError {
    pub error: u32,
    pub argument: i32,
    pub expected: i32,
}

pub type GDExtensionClassMethodCall = unsafe extern "C" fn(
    method_userdata: *mut c_void,
    p_instance: GDExtensionClassInstancePtr,
    p_args: *const GDExtensionConstVariantPtr,
    p_argument_count: GDExtensionInt,
    r_return: GDExtensionVariantPtr,
    r_error: *mut GDExtensionCallError,
);

pub type GDExtensionClassMethodPtrCall = unsafe extern "C" fn(
    method_userdata: *mut c_void,
    p_instance: GDExtensionClassInstancePtr,
    p_args: *const *const c_void,
    r_ret: *mut c_void,
);

#[repr(C)]
pub struct GDExtensionClassMethodInfo {
    pub name: GDExtensionStringNamePtr,
    pub method_userdata: *mut c_void,
    pub call_func: Option<GDExtensionClassMethodCall>,
    pub ptrcall_func: Option<GDExtensionClassMethodPtrCall>,
    pub method_flags: u32,
    pub has_return_value: GDExtensionBool,
    pub return_value_info: *mut GDExtensionPropertyInfo,
    pub return_value_metadata: u32,
    pub argument_count: u32,
    pub arguments_info: *mut GDExtensionPropertyInfo,
    pub arguments_metadata: *mut u32,
    pub default_argument_count: u32,
    pub default_arguments: *mut GDExtensionVariantPtr,
}

// Function pointer signatures from Godot
type FnStringNameNewUtf8 = unsafe extern "C" fn(r_dest: *mut c_void, p_contents: *const c_char);
type FnStringNameNewUtf8Len = unsafe extern "C" fn(r_dest: *mut c_void, p_contents: *const c_char, p_size: GDExtensionInt);
type FnClassdbRegisterExtensionClass6 = unsafe extern "C" fn(
    p_library: GDExtensionClassLibraryPtr,
    p_class_name: GDExtensionConstStringNamePtr,
    p_parent_class_name: GDExtensionConstStringNamePtr,
    p_extension_funcs: *const GDExtensionClassCreationInfo6,
);
type FnClassdbRegisterExtensionClassMethod = unsafe extern "C" fn(
    p_library: GDExtensionClassLibraryPtr,
    p_class_name: GDExtensionConstStringNamePtr,
    p_method_info: *const GDExtensionClassMethodInfo,
);
type FnClassdbRegisterExtensionClassProperty = unsafe extern "C" fn(
    p_library: GDExtensionClassLibraryPtr,
    p_class_name: GDExtensionConstStringNamePtr,
    p_info: *const GDExtensionPropertyInfo,
    p_setter: GDExtensionConstStringNamePtr,
    p_getter: GDExtensionConstStringNamePtr,
);
type FnClassdbRegisterExtensionClassSignal = unsafe extern "C" fn(
    p_library: GDExtensionClassLibraryPtr,
    p_class_name: GDExtensionConstStringNamePtr,
    p_signal_name: GDExtensionConstStringNamePtr,
    p_argument_info: *const GDExtensionPropertyInfo,
    p_argument_count: GDExtensionInt,
);
pub type FnClassdbConstructObject = unsafe extern "C" fn(p_classname: GDExtensionConstStringNamePtr) -> GDExtensionObjectPtr;
pub type FnObjectSetInstance = unsafe extern "C" fn(
    p_godot_object: GDExtensionObjectPtr,
    p_classname: GDExtensionConstStringNamePtr,
    p_instance: GDExtensionClassInstancePtr,
);
#[repr(C)]
pub struct GDExtensionInstanceBindingCallbacks {
    pub create_callback: Option<unsafe extern "C" fn(p_token: *mut c_void, p_instance: *mut c_void) -> *mut c_void>,
    pub free_callback: Option<unsafe extern "C" fn(p_token: *mut c_void, p_instance: *mut c_void, p_binding: *mut c_void)>,
    pub reference_callback: Option<unsafe extern "C" fn(p_token: *mut c_void, p_binding: *mut c_void, p_reference: GDExtensionBool) -> GDExtensionBool>,
}
pub type FnObjectSetInstanceBinding = unsafe extern "C" fn(
    p_object: GDExtensionObjectPtr,
    p_token: *mut c_void,
    p_binding: *mut c_void,
    p_callbacks: *const GDExtensionInstanceBindingCallbacks,
);
pub type FnObjectGetInstanceBinding = unsafe extern "C" fn(
    p_object: GDExtensionObjectPtr,
    p_token: *mut c_void,
    p_callbacks: *const GDExtensionInstanceBindingCallbacks,
) -> *mut c_void;
pub type FnObjectFreeInstanceBinding = unsafe extern "C" fn(
    p_object: GDExtensionObjectPtr,
    p_token: *mut c_void,
);
pub type FnRefSetObject = unsafe extern "C" fn(p_ref: *mut c_void, p_object: GDExtensionObjectPtr);
pub type FnVariantGetInternalPtrFunc = unsafe extern "C" fn(p_type: u32) -> Option<unsafe extern "C" fn(p_variant: GDExtensionVariantPtr) -> *mut c_void>;
pub type FnVariantPtrBuiltinMethod = unsafe extern "C" fn(
    p_base: GDExtensionTypePtr,
    p_args: *const GDExtensionConstTypePtr,
    r_return: GDExtensionTypePtr,
    p_argument_count: i32,
);
pub type FnVariantGetPtrBuiltinMethod = unsafe extern "C" fn(
    p_type: u32,
    p_method: GDExtensionConstStringNamePtr,
    p_hash: GDExtensionInt,
) -> Option<FnVariantPtrBuiltinMethod>;
pub type FnPackedByteIndex = unsafe extern "C" fn(p_self: GDExtensionTypePtr, p_index: GDExtensionInt) -> *mut u8;
pub type FnPackedByteIndexConst = unsafe extern "C" fn(p_self: GDExtensionConstTypePtr, p_index: GDExtensionInt) -> *const u8;
pub type FnPackedInt32Index = unsafe extern "C" fn(p_self: GDExtensionTypePtr, p_index: GDExtensionInt) -> *mut i32;
pub type FnPackedInt32IndexConst = unsafe extern "C" fn(p_self: GDExtensionConstTypePtr, p_index: GDExtensionInt) -> *const i32;
pub type FnPackedFloat32Index = unsafe extern "C" fn(p_self: GDExtensionTypePtr, p_index: GDExtensionInt) -> *mut f32;
pub type FnPackedFloat32IndexConst = unsafe extern "C" fn(p_self: GDExtensionConstTypePtr, p_index: GDExtensionInt) -> *const f32;
pub type FnPackedVector2Index = unsafe extern "C" fn(p_self: GDExtensionTypePtr, p_index: GDExtensionInt) -> *mut [f32; 2];
pub type FnPackedVector2IndexConst = unsafe extern "C" fn(p_self: GDExtensionConstTypePtr, p_index: GDExtensionInt) -> *const [f32; 2];
pub type FnPackedVector3Index = unsafe extern "C" fn(p_self: GDExtensionTypePtr, p_index: GDExtensionInt) -> *mut [f32; 3];
pub type FnPackedVector3IndexConst = unsafe extern "C" fn(p_self: GDExtensionConstTypePtr, p_index: GDExtensionInt) -> *const [f32; 3];
pub type FnVariantFromTypeCtor = unsafe extern "C" fn(r_dest: *mut c_void, p_src: *const c_void);
pub type FnVariantToTypeCtor = unsafe extern "C" fn(r_dest: *mut c_void, p_src: *mut c_void);
pub type FnVariantPtrDestructor = unsafe extern "C" fn(p_base: *mut c_void);
pub type FnVariantNewCopy = unsafe extern "C" fn(r_dest: *mut c_void, p_src: *const c_void);
pub type FnVariantDestroy = unsafe extern "C" fn(p_self: *mut c_void);
pub type FnVariantNewNil = unsafe extern "C" fn(r_dest: *mut c_void);
pub type FnVariantConstruct = unsafe extern "C" fn(
    p_type: u32,
    r_base: *mut c_void,
    p_args: *const *const c_void,
    p_argument_count: i32,
    r_error: *mut GDExtensionCallError,
);
pub type FnGetVariantFromTypeConstructor = unsafe extern "C" fn(p_type: u32) -> Option<FnVariantFromTypeCtor>;
pub type FnGetVariantToTypeConstructor = unsafe extern "C" fn(p_type: u32) -> Option<FnVariantToTypeCtor>;
pub type FnObjectGetInstanceId = unsafe extern "C" fn(p_object: *const c_void) -> u64;
pub type FnObjectGetInstanceFromId = unsafe extern "C" fn(p_instance_id: u64) -> *mut c_void;
pub type FnClassdbRegisterExtensionClassIntegerConstant = unsafe extern "C" fn(
    p_library: GDExtensionClassLibraryPtr,
    p_class_name: GDExtensionConstStringNamePtr,
    p_enum_name: GDExtensionConstStringNamePtr,
    p_constant_name: GDExtensionConstStringNamePtr,
    p_constant_value: GDExtensionInt,
    p_is_bitfield: GDExtensionBool,
);
pub type FnClassdbRegisterExtensionClassPropertyGroup = unsafe extern "C" fn(
    p_library: GDExtensionClassLibraryPtr,
    p_class_name: GDExtensionConstStringNamePtr,
    p_group_name: GDExtensionConstStringPtr,
    p_prefix: GDExtensionConstStringPtr,
);
pub type FnClassdbRegisterExtensionClassPropertySubgroup = unsafe extern "C" fn(
    p_library: GDExtensionClassLibraryPtr,
    p_class_name: GDExtensionConstStringNamePtr,
    p_subgroup_name: GDExtensionConstStringPtr,
    p_prefix: GDExtensionConstStringPtr,
);
pub type FnStringNewWithUtf8Chars = unsafe extern "C" fn(
    r_dest: *mut c_void,
    p_contents: *const c_char,
);
pub type FnStringNewWithUtf8CharsLen = unsafe extern "C" fn(
    r_dest: *mut c_void,
    p_contents: *const c_char,
    p_size: GDExtensionInt,
);

pub type GDExtensionConstObjectPtr = *const c_void;
pub type GDExtensionUninitializedVariantPtr = *mut c_void;
pub type GDExtensionMethodBindPtr = *mut c_void;

pub type FnObjectHasScriptMethod = unsafe extern "C" fn(
    p_object: GDExtensionConstObjectPtr,
    p_method: GDExtensionConstStringNamePtr,
) -> GDExtensionBool;
pub type FnObjectCallScriptMethod = unsafe extern "C" fn(
    p_object: GDExtensionObjectPtr,
    p_method: GDExtensionConstStringNamePtr,
    p_args: *const GDExtensionConstVariantPtr,
    p_argument_count: GDExtensionInt,
    r_return: GDExtensionUninitializedVariantPtr,
    r_error: *mut GDExtensionCallError,
);
pub type FnClassdbRegisterExtensionClassVirtualMethod = unsafe extern "C" fn(
    library: GDExtensionClassLibraryPtr,
    class_name: GDExtensionConstStringNamePtr,
    method_info: *const GDExtensionClassVirtualMethodInfo,
);
pub type FnClassdbGetMethodBind = unsafe extern "C" fn(
    class_name: GDExtensionConstStringNamePtr,
    method_name: GDExtensionConstStringNamePtr,
    hash: i64,
) -> GDExtensionMethodBindPtr;
pub type FnObjectMethodBindPtrcall = unsafe extern "C" fn(
    method_bind: GDExtensionMethodBindPtr,
    instance: GDExtensionObjectPtr,
    args: *const *const c_void,
    ret: *mut c_void,
);

pub type FnVariantCall = unsafe extern "C" fn(
    p_self: GDExtensionVariantPtr,
    p_method: GDExtensionConstStringNamePtr,
    p_args: *const GDExtensionConstVariantPtr,
    p_argcount: GDExtensionInt,
    r_return: GDExtensionUninitializedVariantPtr,
    r_error: *mut GDExtensionCallError,
);
pub type FnVariantGetNamed = unsafe extern "C" fn(
    p_self: GDExtensionConstVariantPtr,
    p_key: GDExtensionConstStringNamePtr,
    r_ret: GDExtensionUninitializedVariantPtr,
    r_valid: *mut GDExtensionBool,
);
pub type FnVariantStringify = unsafe extern "C" fn(
    p_self: GDExtensionConstVariantPtr,
    r_ret: GDExtensionStringPtr,
);
pub type FnStringToUtf8Chars = unsafe extern "C" fn(
    p_self: GDExtensionConstStringPtr,
    r_text: *mut c_char,
    p_max_write_length: GDExtensionInt,
) -> GDExtensionInt;
pub type FnVariantGetPtrDestructor = unsafe extern "C" fn(
    p_type: u32,
) -> Option<unsafe extern "C" fn(p_base: *mut c_void)>;

#[repr(C)]
pub struct GDExtensionClassVirtualMethodInfo {
    pub name: GDExtensionStringNamePtr,
    pub method_flags: u32,
    pub return_value: GDExtensionPropertyInfo,
    pub return_value_metadata: u32,
    pub argument_count: u32,
    pub arguments: *mut GDExtensionPropertyInfo,
    pub arguments_metadata: *mut u32,
}

pub static GLOBAL_GET_SINGLETON: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub type FnGlobalGetSingleton = unsafe extern "C" fn(p_name: GDExtensionConstStringNamePtr) -> GDExtensionObjectPtr;

pub static GET_PROC_ADDRESS: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static STRING_NAME_NEW: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static STRING_NAME_NEW_AND_LEN: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static STRING_NEW_WITH_UTF8_CHARS: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static STRING_NEW_WITH_UTF8_CHARS_AND_LEN: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static CLASSDB_REGISTER_CLASS6: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static CLASSDB_UNREGISTER_CLASS: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub type FnClassdbUnregisterExtensionClass = unsafe extern "C" fn(GDExtensionClassLibraryPtr, *const c_void);
pub static REGISTERED_CLASSES: LazyLock<Mutex<Vec<usize>>> = LazyLock::new(|| Mutex::new(Vec::new()));
pub static CLASSDB_REGISTER_METHOD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static CLASSDB_REGISTER_PROPERTY: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static CLASSDB_REGISTER_PROPERTY_GROUP: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static CLASSDB_REGISTER_PROPERTY_SUBGROUP: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static CLASSDB_REGISTER_SIGNAL: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static CLASSDB_REGISTER_INTEGER_CONSTANT: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static CLASSDB_CONSTRUCT_OBJECT: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static OBJECT_SET_INSTANCE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static OBJECT_SET_INSTANCE_BINDING: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static OBJECT_GET_INSTANCE_BINDING: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static OBJECT_FREE_INSTANCE_BINDING: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static LIBRARY_TOKEN: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static REF_SET_OBJECT: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static DICTIONARY_GET_INTERNAL_PTR: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_BYTE_GET_INTERNAL_PTR: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_INT32_GET_INTERNAL_PTR: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_FLOAT32_GET_INTERNAL_PTR: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_VECTOR2_GET_INTERNAL_PTR: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_VECTOR3_GET_INTERNAL_PTR: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_BYTE_OPERATOR_INDEX: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_INT32_OPERATOR_INDEX: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_FLOAT32_OPERATOR_INDEX: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_VECTOR2_OPERATOR_INDEX: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_VECTOR3_OPERATOR_INDEX: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_BYTE_OPERATOR_INDEX_CONST: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_INT32_OPERATOR_INDEX_CONST: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_FLOAT32_OPERATOR_INDEX_CONST: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_VECTOR2_OPERATOR_INDEX_CONST: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_VECTOR3_OPERATOR_INDEX_CONST: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_BYTE_SIZE_METHOD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_INT32_SIZE_METHOD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_FLOAT32_SIZE_METHOD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_VECTOR2_SIZE_METHOD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_VECTOR3_SIZE_METHOD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_BYTE_RESIZE_METHOD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_INT32_RESIZE_METHOD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_FLOAT32_RESIZE_METHOD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_VECTOR2_RESIZE_METHOD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static PACKED_VECTOR3_RESIZE_METHOD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static VARIANT_NEW_COPY: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static VARIANT_DESTROY: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static VARIANT_NEW_NIL: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static VARIANT_CONSTRUCT: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static GET_FROM_TYPE_CTOR: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static GET_TO_TYPE_CTOR: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static OBJECT_GET_ID: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static OBJECT_GET_FROM_ID: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static OBJECT_HAS_SCRIPT_METHOD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static OBJECT_CALL_SCRIPT_METHOD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static CLASSDB_REGISTER_VIRTUAL_METHOD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static CLASSDB_GET_METHOD_BIND: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static OBJECT_METHOD_BIND_PTRCALL: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static VARIANT_CALL: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static VARIANT_GET_NAMED: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static VARIANT_GET_TYPE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub type FnVariantGetType = unsafe extern "C" fn(p_self: GDExtensionConstVariantPtr) -> u32;

const VARIANT_CTOR_TABLE_LEN: usize = 64;
static mut FROM_TYPE_CTORS: [Option<FnVariantFromTypeCtor>; VARIANT_CTOR_TABLE_LEN] = [None; VARIANT_CTOR_TABLE_LEN];
static mut TO_TYPE_CTORS: [Option<FnVariantToTypeCtor>; VARIANT_CTOR_TABLE_LEN] = [None; VARIANT_CTOR_TABLE_LEN];
static mut PTR_DESTRUCTORS: [Option<FnVariantPtrDestructor>; VARIANT_CTOR_TABLE_LEN] = [None; VARIANT_CTOR_TABLE_LEN];
static TYPE_TABLES_READY: AtomicBool = AtomicBool::new(false);

#[inline(always)]
pub unsafe fn get_cached_from_type_ctor(vtype: u32) -> Option<FnVariantFromTypeCtor> {
    let idx = vtype as usize;
    if idx < VARIANT_CTOR_TABLE_LEN && TYPE_TABLES_READY.load(Ordering::Relaxed) {
        return FROM_TYPE_CTORS[idx];
    }
    let get_ctor_ptr = GET_FROM_TYPE_CTOR.load(Ordering::Relaxed);
    if !get_ctor_ptr.is_null() {
        let get_ctor: FnGetVariantFromTypeConstructor = std::mem::transmute(get_ctor_ptr);
        return get_ctor(vtype);
    }
    None
}

#[inline(always)]
pub unsafe fn get_cached_to_type_ctor(vtype: u32) -> Option<FnVariantToTypeCtor> {
    let idx = vtype as usize;
    if idx < VARIANT_CTOR_TABLE_LEN && TYPE_TABLES_READY.load(Ordering::Relaxed) {
        return TO_TYPE_CTORS[idx];
    }
    let get_ctor_ptr = GET_TO_TYPE_CTOR.load(Ordering::Relaxed);
    if !get_ctor_ptr.is_null() {
        let get_ctor: FnGetVariantToTypeConstructor = std::mem::transmute(get_ctor_ptr);
        return get_ctor(vtype);
    }
    None
}

#[inline(always)]
pub unsafe fn get_cached_ptr_destructor(vtype: u32) -> Option<FnVariantPtrDestructor> {
    let idx = vtype as usize;
    if idx < VARIANT_CTOR_TABLE_LEN && TYPE_TABLES_READY.load(Ordering::Relaxed) {
        return PTR_DESTRUCTORS[idx];
    }
    let get_dtor_ptr = VARIANT_GET_PTR_DESTRUCTOR.load(Ordering::Relaxed);
    if !get_dtor_ptr.is_null() {
        let get_dtor: FnVariantGetPtrDestructor = std::mem::transmute(get_dtor_ptr);
        return get_dtor(vtype);
    }
    None
}

#[inline(always)]
pub unsafe fn destroy_type_ptr(vtype: u32, ptr: *mut c_void) {
    if !ptr.is_null() {
        if let Some(dtor) = get_cached_ptr_destructor(vtype) {
            dtor(ptr);
        }
    }
}

pub unsafe fn variant_get_type(var: GDExtensionConstVariantPtr) -> u32 {
    let ptr = VARIANT_GET_TYPE.load(Ordering::Relaxed);
    if !ptr.is_null() && !var.is_null() {
        let f: FnVariantGetType = std::mem::transmute(ptr);
        f(var)
    } else {
        GDEXTENSION_VARIANT_TYPE_NIL
    }
}

pub unsafe fn variant_from_string(r_dest: GDExtensionVariantPtr, s: &str) {
    if let Some(ctor) = get_cached_from_type_ctor(GDEXTENSION_VARIANT_TYPE_STRING) {
        let ms = ManagedString::new(s);
        ctor(r_dest, ms.as_ptr());
        return;
    }
    let s_sn = ManagedStringName::new(s);
    variant_from_string_name(r_dest, s_sn.as_ptr());
}

pub static VARIANT_STRINGIFY: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static STRING_TO_UTF8_CHARS: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static VARIANT_GET_PTR_DESTRUCTOR: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static STRING_DESTRUCTOR: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static STRING_NAME_DESTRUCTOR: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());

pub static EDITOR_HELP_LOAD_XML: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static EDITOR_HELP_LOAD_XML_AND_LEN: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub type FnEditorHelpLoadXmlFromUtf8Chars = unsafe extern "C" fn(p_data: *const c_char);
pub type FnEditorHelpLoadXmlFromUtf8CharsAndLen = unsafe extern "C" fn(p_data: *const c_char, p_size: i64);

pub static REGISTERED_XML_DOCS: LazyLock<Mutex<Vec<&'static str>>> = LazyLock::new(|| Mutex::new(Vec::new()));

pub static EDITOR_DOCS_LOADED: AtomicBool = AtomicBool::new(false);

/// Registers a class documentation XML string to be loaded into the Godot Editor help system.
pub fn register_class_doc_xml(xml: &'static str) {
    if let Ok(mut list) = REGISTERED_XML_DOCS.lock() {
        list.push(xml);
    }
    if EDITOR_DOCS_LOADED.load(Ordering::Relaxed) {
        load_xml_documentation(xml);
    }
}

/// Loads all registered XML documentation strings into Godot's EditorHelp.
pub fn load_registered_editor_help() {
    unsafe {
        if !engine_is_editor_hint() {
            return;
        }
    }
    EDITOR_DOCS_LOADED.store(true, Ordering::Release);
    if let Ok(list) = REGISTERED_XML_DOCS.lock() {
        for xml in list.iter() {
            load_xml_documentation(xml);
        }
    }
}

/// Directly feeds an XML documentation buffer into Godot's EditorHelp.
pub fn load_xml_documentation(xml_str: &str) {
    let fn_ptr_len = EDITOR_HELP_LOAD_XML_AND_LEN.load(Ordering::Relaxed);
    if !fn_ptr_len.is_null() {
        let f: FnEditorHelpLoadXmlFromUtf8CharsAndLen = unsafe { std::mem::transmute(fn_ptr_len) };
        unsafe {
            f(xml_str.as_ptr() as *const c_char, xml_str.len() as i64);
        }
        return;
    }
    let fn_ptr = EDITOR_HELP_LOAD_XML.load(Ordering::Relaxed);
    if !fn_ptr.is_null() {
        if let Ok(c_str) = std::ffi::CString::new(xml_str) {
            let f: FnEditorHelpLoadXmlFromUtf8Chars = unsafe { std::mem::transmute(fn_ptr) };
            unsafe {
                f(c_str.as_ptr());
            }
        }
    }
}

pub static ENGINE_SINGLETON: AtomicPtr<c_void> = AtomicPtr::new(std::ptr::null_mut());
// 0 = uninitialized, 1 = false, 2 = true
static CACHED_IS_EDITOR_HINT: AtomicU8 = AtomicU8::new(0);
pub static METHOD_ENGINE_IS_EDITOR_HINT: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_ENGINE_GET_PHYSICS_FRAMES: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());

pub static METHOD_OBJECT_IS_CLASS: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());

pub static METHOD_SET_PROCESS: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_SET_PHYSICS_PROCESS: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_GET_PROCESS_DELTA: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_GET_PHYSICS_PROCESS_DELTA: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE_IS_INSIDE_TREE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE_GET_PARENT: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE_GET_OWNER: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE_SET_OWNER: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE_MOVE_CHILD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE_GET_INDEX: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE_SET_PROCESS_MODE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE_QUEUE_FREE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE_ADD_CHILD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE_REMOVE_CHILD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE_REPARENT: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE_GET_TREE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE_GET_CHILD_COUNT: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE_GET_CHILD: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_SCENE_TREE_GET_CURRENT_SCENE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_COLLISION_SHAPE3D_GET_SHAPE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_COLLISION_OBJECT_SHAPE_FIND_OWNER: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_COLLISION_OBJECT_SHAPE_OWNER_GET_OWNER: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());

pub static METHOD_SET_CENTER_OF_MASS_MODE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_SET_GRAVITY_SCALE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_GET_GRAVITY_SCALE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_SET_FREEZE_ENABLED: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_SET_FREEZE_MODE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_SET_LINEAR_VELOCITY: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_GET_LINEAR_VELOCITY: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_SET_ANGULAR_VELOCITY: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_GET_ANGULAR_VELOCITY: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_SET_USE_CUSTOM_INTEGRATOR: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_IS_USING_CUSTOM_INTEGRATOR: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_IS_LOCK_ROTATION_ENABLED: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_SET_LOCK_ROTATION_ENABLED: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_SET_MASS: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_GET_MASS: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_SET_CENTER_OF_MASS: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_GET_CENTER_OF_MASS: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_SET_CONTACT_MONITOR: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_SET_MAX_CONTACTS_REPORTED: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());

pub static METHOD_NODE3D_GET_GLOBAL_TRANSFORM: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE3D_SET_GLOBAL_TRANSFORM: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE3D_GET_GLOBAL_POSITION: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE3D_SET_GLOBAL_POSITION: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE3D_GET_TRANSFORM: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE3D_SET_TRANSFORM: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE3D_SET_NOTIFY_TRANSFORM: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE3D_GET_ROTATION: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE3D_SET_ROTATION: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE3D_GET_ROTATION_DEGREES: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE3D_SET_ROTATION_DEGREES: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE3D_SET_SCALE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE3D_IS_VISIBLE_IN_TREE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE3D_IS_VISIBLE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_NODE3D_SET_VISIBLE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_RIGIDBODY_IS_SLEEPING: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());

pub static METHOD_STATE_GET_CONTACT_COUNT: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_GET_CONTACT_LOCAL_SHAPE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_GET_CONTACT_IMPULSE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_GET_CONTACT_LOCAL_NORMAL: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_GET_CONTACT_LOCAL_POSITION: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_GET_CONTACT_COLLIDER_POSITION: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_GET_CONTACT_COLLIDER_VELOCITY: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_GET_CONTACT_COLLIDER_OBJECT: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_GET_LINEAR_VELOCITY: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_SET_LINEAR_VELOCITY: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_GET_ANGULAR_VELOCITY: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_SET_ANGULAR_VELOCITY: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_GET_TRANSFORM: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_SET_TRANSFORM: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_GET_TOTAL_GRAVITY: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_RIGIDBODY_APPLY_CENTRAL_IMPULSE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_RIGIDBODY_APPLY_TORQUE_IMPULSE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_APPLY_CENTRAL_IMPULSE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_APPLY_CENTRAL_FORCE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_APPLY_TORQUE: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_GET_INVERSE_MASS: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_GET_INVERSE_INERTIA_TENSOR: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static METHOD_STATE_GET_STEP: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());

pub static DICTIONARY_OPERATOR_INDEX: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub type FnDictionaryOperatorIndex = unsafe extern "C" fn(p_self: GDExtensionTypePtr, p_key: GDExtensionConstVariantPtr) -> GDExtensionVariantPtr;

pub struct ManagedStringName(pub usize);
impl ManagedStringName {
    pub fn new(name: &str) -> Self {
        let mut sn: usize = 0;
        let sn_len_ptr = STRING_NAME_NEW_AND_LEN.load(Ordering::Relaxed);
        if !sn_len_ptr.is_null() {
            let sn_fn: FnStringNameNewUtf8Len = unsafe { std::mem::transmute(sn_len_ptr) };
            unsafe {
                sn_fn(
                    &mut sn as *mut _ as *mut c_void,
                    name.as_ptr() as *const c_char,
                    name.len() as GDExtensionInt,
                );
            }
            return ManagedStringName(sn);
        }
        let c_str = std::ffi::CString::new(name).unwrap_or_default();
        let sn_ptr = STRING_NAME_NEW.load(Ordering::Relaxed);
        if !sn_ptr.is_null() {
            let sn_fn: FnStringNameNewUtf8 = unsafe { std::mem::transmute(sn_ptr) };
            unsafe {
                sn_fn(&mut sn as *mut _ as *mut c_void, c_str.as_ptr());
            }
        }
        ManagedStringName(sn)
    }

    #[inline(always)]
    pub fn as_ptr(&self) -> GDExtensionConstStringNamePtr {
        &self.0 as *const _ as *const c_void
    }

    /// Consumes this `ManagedStringName` without running `Drop`, transferring ownership of the raw handle.
    #[inline(always)]
    pub fn into_raw(mut self) -> usize {
        let raw = self.0;
        self.0 = 0;
        raw
    }
}

impl Drop for ManagedStringName {
    #[inline]
    fn drop(&mut self) {
        if self.0 != 0 {
            let dtor_ptr = STRING_NAME_DESTRUCTOR.load(Ordering::Relaxed);
            if !dtor_ptr.is_null() {
                let dtor: FnVariantPtrDestructor = unsafe { std::mem::transmute(dtor_ptr) };
                unsafe {
                    dtor(&mut self.0 as *mut _ as *mut c_void);
                }
            }
            self.0 = 0;
        }
    }
}

pub fn get_cached_string_name(name: &str) -> GDExtensionConstStringNamePtr {
    static STRING_NAME_CACHE: LazyLock<RwLock<FxHashMap<Box<str>, &'static ManagedStringName>>> =
        LazyLock::new(|| RwLock::new(FxHashMap::default()));

    if let Ok(map) = STRING_NAME_CACHE.read() {
        if let Some(sn) = map.get(name) {
            return sn.as_ptr();
        }
    }

    let mut map = STRING_NAME_CACHE.write().unwrap_or_else(|e| e.into_inner());
    if let Some(sn) = map.get(name) {
        return sn.as_ptr();
    }
    let boxed: &'static ManagedStringName = Box::leak(Box::new(ManagedStringName::new(name)));
    map.insert(Box::<str>::from(name), boxed);
    boxed.as_ptr()
}

pub struct ManagedString(pub usize);
impl ManagedString {
    pub fn new(s: &str) -> Self {
        let mut str_val: usize = 0;
        let s_len_ptr = STRING_NEW_WITH_UTF8_CHARS_AND_LEN.load(Ordering::Relaxed);
        if !s_len_ptr.is_null() {
            let s_fn: FnStringNewWithUtf8CharsLen = unsafe { std::mem::transmute(s_len_ptr) };
            unsafe {
                s_fn(
                    &mut str_val as *mut _ as *mut c_void,
                    s.as_ptr() as *const c_char,
                    s.len() as GDExtensionInt,
                );
            }
            return ManagedString(str_val);
        }
        let c_str = std::ffi::CString::new(s).unwrap_or_default();
        let s_ptr = STRING_NEW_WITH_UTF8_CHARS.load(Ordering::Relaxed);
        if !s_ptr.is_null() {
            let s_fn: FnStringNewWithUtf8Chars = unsafe { std::mem::transmute(s_ptr) };
            unsafe {
                s_fn(&mut str_val as *mut _ as *mut c_void, c_str.as_ptr());
            }
        }
        ManagedString(str_val)
    }

    #[inline(always)]
    pub fn as_ptr(&self) -> GDExtensionConstStringPtr {
        &self.0 as *const _ as *const c_void
    }

    /// Consumes this `ManagedString` without running `Drop`, transferring ownership of the raw handle.
    #[inline(always)]
    pub fn into_raw(mut self) -> usize {
        let raw = self.0;
        self.0 = 0;
        raw
    }
}

impl Drop for ManagedString {
    #[inline]
    fn drop(&mut self) {
        if self.0 != 0 {
            let dtor_ptr = STRING_DESTRUCTOR.load(Ordering::Relaxed);
            if !dtor_ptr.is_null() {
                let dtor: FnVariantPtrDestructor = unsafe { std::mem::transmute(dtor_ptr) };
                unsafe {
                    dtor(&mut self.0 as *mut _ as *mut c_void);
                }
            }
            self.0 = 0;
        }
    }
}

pub unsafe fn string_ptr_to_rust_string(str_ptr: GDExtensionConstStringPtr) -> String {
    let to_utf8_ptr = STRING_TO_UTF8_CHARS.load(Ordering::Relaxed);
    if str_ptr.is_null() || to_utf8_ptr.is_null() {
        return String::new();
    }
    let to_utf8_fn: FnStringToUtf8Chars = std::mem::transmute(to_utf8_ptr);
    let len = to_utf8_fn(str_ptr, std::ptr::null_mut(), 0);
    if len <= 0 {
        return String::new();
    }
    let mut buf = vec![0u8; len as usize];
    to_utf8_fn(str_ptr, buf.as_mut_ptr() as *mut c_char, len);
    String::from_utf8_lossy(&buf).into_owned()
}

pub unsafe fn write_rust_string_to_godot_string(dest: *mut c_void, s: &str) {
    if dest.is_null() {
        return;
    }
    destroy_type_ptr(GDEXTENSION_VARIANT_TYPE_STRING, dest);
    let s_len_ptr = STRING_NEW_WITH_UTF8_CHARS_AND_LEN.load(Ordering::Relaxed);
    if !s_len_ptr.is_null() {
        let s_fn: FnStringNewWithUtf8CharsLen = std::mem::transmute(s_len_ptr);
        s_fn(dest, s.as_ptr() as *const c_char, s.len() as GDExtensionInt);
        return;
    }
    let s_ptr = STRING_NEW_WITH_UTF8_CHARS.load(Ordering::Relaxed);
    if !s_ptr.is_null() {
        let c_str = std::ffi::CString::new(s).unwrap_or_default();
        let s_fn: FnStringNewWithUtf8Chars = std::mem::transmute(s_ptr);
        s_fn(dest, c_str.as_ptr());
    }
}

pub fn get_empty_string_ptr() -> GDExtensionConstStringPtr {
    static EMPTY: LazyLock<ManagedString> = LazyLock::new(|| ManagedString::new(""));
    EMPTY.as_ptr()
}

pub fn get_empty_string_name_ptr() -> GDExtensionConstStringNamePtr {
    static EMPTY_SN: LazyLock<ManagedStringName> = LazyLock::new(|| ManagedStringName::new(""));
    EMPTY_SN.as_ptr()
}

pub unsafe fn variant_new_nil(r_dest: GDExtensionVariantPtr) {
    let f_ptr = VARIANT_NEW_NIL.load(Ordering::Relaxed);
    if !f_ptr.is_null() {
        let f: FnVariantNewNil = std::mem::transmute(f_ptr);
        f(r_dest);
    }
}

pub unsafe fn variant_copy(r_dest: GDExtensionVariantPtr, p_src: GDExtensionConstVariantPtr) {
    let copy_ptr = VARIANT_NEW_COPY.load(Ordering::Relaxed);
    if !copy_ptr.is_null() {
        let copy_fn: FnVariantNewCopy = std::mem::transmute(copy_ptr);
        copy_fn(r_dest, p_src);
    }
}

pub unsafe fn variant_from_int(r_dest: GDExtensionVariantPtr, val: i64) {
    if let Some(ctor) = get_cached_from_type_ctor(GDEXTENSION_VARIANT_TYPE_INT) {
        ctor(r_dest, &val as *const _ as *const c_void);
        return;
    }
    variant_new_nil(r_dest);
}

pub unsafe fn variant_from_bool(r_dest: GDExtensionVariantPtr, val: bool) {
    if let Some(ctor) = get_cached_from_type_ctor(GDEXTENSION_VARIANT_TYPE_BOOL) {
        let b: u8 = if val { 1 } else { 0 };
        ctor(r_dest, &b as *const _ as *const c_void);
        return;
    }
    variant_new_nil(r_dest);
}

pub unsafe fn variant_from_object(r_dest: GDExtensionVariantPtr, obj: *mut c_void) {
    if let Some(ctor) = get_cached_from_type_ctor(GDEXTENSION_VARIANT_TYPE_OBJECT) {
        ctor(r_dest, &obj as *const _ as *const c_void);
        return;
    }
    variant_new_nil(r_dest);
}

pub unsafe fn variant_from_dictionary(r_dest: GDExtensionVariantPtr) {
    let construct_ptr = VARIANT_CONSTRUCT.load(Ordering::Relaxed);
    if !construct_ptr.is_null() {
        let construct: FnVariantConstruct = std::mem::transmute(construct_ptr);
        let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };
        construct(GDEXTENSION_VARIANT_TYPE_DICTIONARY, r_dest, std::ptr::null(), 0, &mut err);
    } else {
        variant_new_nil(r_dest);
    }
}

pub unsafe fn variant_from_array(r_dest: GDExtensionVariantPtr) {
    let construct_ptr = VARIANT_CONSTRUCT.load(Ordering::Relaxed);
    if !construct_ptr.is_null() {
        let construct: FnVariantConstruct = std::mem::transmute(construct_ptr);
        let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };
        construct(GDEXTENSION_VARIANT_TYPE_ARRAY, r_dest, std::ptr::null(), 0, &mut err);
    } else {
        variant_new_nil(r_dest);
    }
}

pub unsafe fn variant_to_int(var: GDExtensionConstVariantPtr) -> i64 {
    let mut val: i64 = 0;
    if !var.is_null() {
        if let Some(ctor) = get_cached_to_type_ctor(GDEXTENSION_VARIANT_TYPE_INT) {
            ctor(&mut val as *mut _ as *mut c_void, var as *mut c_void);
        }
    }
    val
}

pub unsafe fn variant_to_object(var: GDExtensionConstVariantPtr) -> *mut c_void {
    let mut obj: *mut c_void = std::ptr::null_mut();
    if !var.is_null() {
        if let Some(ctor) = get_cached_to_type_ctor(GDEXTENSION_VARIANT_TYPE_OBJECT) {
            ctor(&mut obj as *mut _ as *mut c_void, var as *mut c_void);
        }
    }
    obj
}

pub unsafe fn variant_to_bool(var: GDExtensionConstVariantPtr) -> bool {
    let mut b: u8 = 0;
    if !var.is_null() {
        if let Some(ctor) = get_cached_to_type_ctor(GDEXTENSION_VARIANT_TYPE_BOOL) {
            ctor(&mut b as *mut _ as *mut c_void, var as *mut c_void);
        }
    }
    b != 0
}

pub unsafe fn variant_from_float(r_dest: GDExtensionVariantPtr, val: f64) {
    if let Some(ctor) = get_cached_from_type_ctor(GDEXTENSION_VARIANT_TYPE_FLOAT) {
        ctor(r_dest, &val as *const _ as *const c_void);
        return;
    }
    variant_new_nil(r_dest);
}

pub unsafe fn variant_to_float(var: GDExtensionConstVariantPtr) -> f64 {
    let mut val: f64 = 0.0;
    if !var.is_null() {
        if let Some(ctor) = get_cached_to_type_ctor(GDEXTENSION_VARIANT_TYPE_FLOAT) {
            ctor(&mut val as *mut _ as *mut c_void, var as *mut c_void);
        }
    }
    val
}

pub unsafe fn variant_from_vector2(r_dest: GDExtensionVariantPtr, val: [f32; 2]) {
    if let Some(ctor) = get_cached_from_type_ctor(GDEXTENSION_VARIANT_TYPE_VECTOR2) {
        ctor(r_dest, val.as_ptr() as *const c_void);
        return;
    }
    variant_new_nil(r_dest);
}

pub unsafe fn variant_to_vector2(var: GDExtensionConstVariantPtr) -> [f32; 2] {
    let mut val = [0.0f32; 2];
    if !var.is_null() {
        if let Some(ctor) = get_cached_to_type_ctor(GDEXTENSION_VARIANT_TYPE_VECTOR2) {
            ctor(val.as_mut_ptr() as *mut c_void, var as *mut c_void);
        }
    }
    val
}

pub unsafe fn variant_from_vector3(r_dest: GDExtensionVariantPtr, val: [f32; 3]) {
    if let Some(ctor) = get_cached_from_type_ctor(GDEXTENSION_VARIANT_TYPE_VECTOR3) {
        ctor(r_dest, val.as_ptr() as *const c_void);
        return;
    }
    variant_new_nil(r_dest);
}

pub unsafe fn variant_to_vector3(var: GDExtensionConstVariantPtr) -> [f32; 3] {
    let mut val = [0.0f32; 3];
    if !var.is_null() {
        if let Some(ctor) = get_cached_to_type_ctor(GDEXTENSION_VARIANT_TYPE_VECTOR3) {
            ctor(val.as_mut_ptr() as *mut c_void, var as *mut c_void);
        }
    }
    val
}

#[inline]
fn alloc_leaked_variant() -> GDExtensionVariantPtr {
    let raw = Box::leak(Box::new(std::mem::ManuallyDrop::new(VariantBuffer::zeroed())));
    raw.data.as_mut_ptr() as GDExtensionVariantPtr
}

pub unsafe fn create_default_variant(vtype: u32) -> GDExtensionVariantPtr {
    let raw = alloc_leaked_variant();
    construct_default_variant(raw, vtype);
    raw
}

pub unsafe fn create_bool_variant(val: bool) -> GDExtensionVariantPtr {
    let raw = alloc_leaked_variant();
    variant_from_bool(raw, val);
    raw
}

pub unsafe fn create_int_variant(val: i64) -> GDExtensionVariantPtr {
    let raw = alloc_leaked_variant();
    variant_from_int(raw, val);
    raw
}

pub unsafe fn create_float_variant(val: f64) -> GDExtensionVariantPtr {
    let raw = alloc_leaked_variant();
    variant_from_float(raw, val);
    raw
}

pub unsafe fn create_array_variant() -> GDExtensionVariantPtr {
    create_default_variant(GDEXTENSION_VARIANT_TYPE_ARRAY)
}

pub unsafe fn create_string_variant(val: &str) -> GDExtensionVariantPtr {
    let raw = alloc_leaked_variant();
    variant_from_string(raw, val);
    raw
}

pub unsafe fn create_nil_variant() -> GDExtensionVariantPtr {
    let raw = alloc_leaked_variant();
    variant_new_nil(raw);
    raw
}

pub unsafe fn create_vector3_variant(val: [f32; 3]) -> GDExtensionVariantPtr {
    let raw = alloc_leaked_variant();
    variant_from_vector3(raw, val);
    raw
}

pub unsafe fn construct_default_variant(r_dest: GDExtensionVariantPtr, prop_type: u32) {
    let construct_ptr = VARIANT_CONSTRUCT.load(Ordering::Relaxed);
    if !construct_ptr.is_null() {
        let construct: FnVariantConstruct = std::mem::transmute(construct_ptr);
        let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };
        construct(prop_type, r_dest, std::ptr::null(), 0, &mut err);
    } else {
        variant_new_nil(r_dest);
    }
}

pub struct BoundPropInfo {
    pub name: &'static str,
    pub name_sn: usize,
    pub prop_type: u32,
    pub setter_name: &'static str,
    pub getter_name: &'static str,
    pub default_int: i64,
    pub default_float: f64,
}

pub unsafe fn object_get_instance_id(obj: *const c_void) -> u64 {
    let f_ptr = OBJECT_GET_ID.load(Ordering::Relaxed);
    if !f_ptr.is_null() && !obj.is_null() {
        let f: FnObjectGetInstanceId = std::mem::transmute(f_ptr);
        return f(obj);
    }
    0
}

pub unsafe fn object_get_instance_from_id(id: u64) -> *mut c_void {
    let f_ptr = OBJECT_GET_FROM_ID.load(Ordering::Relaxed);
    if !f_ptr.is_null() && id != 0 {
        let f: FnObjectGetInstanceFromId = std::mem::transmute(f_ptr);
        return f(id);
    }
    std::ptr::null_mut()
}

pub struct RustClassDescriptor {
    pub name: &'static str,
    pub parent: &'static str,
    pub base_godot_class: &'static str,
    pub class_sn: usize,
    pub parent_sn: usize,
    pub base_sn: usize,
    pub notif_fwd: &'static [fn(&RustNodeInstance, i32)],
    pub notif_rev: &'static [fn(&RustNodeInstance, i32)],
    pub prop_set_chain: &'static [fn(&RustNodeInstance, usize, GDExtensionConstVariantPtr) -> bool],
    pub virtual_chain: &'static [fn(&str) -> Option<GDExtensionClassCallVirtual>],
    pub factory: Option<fn(GDExtensionObjectPtr) -> Box<dyn std::any::Any + Send + Sync>>,
}

#[repr(C, align(8))]
pub struct VariantBuffer {
    pub data: [u8; 48],
}

impl VariantBuffer {
    #[inline(always)]
    pub fn zeroed() -> Self {
        Self { data: [0u8; 48] }
    }

    #[inline(always)]
    pub fn as_ptr(&self) -> GDExtensionConstVariantPtr {
        self.data.as_ptr() as GDExtensionConstVariantPtr
    }

    #[inline(always)]
    pub fn as_mut_ptr(&mut self) -> GDExtensionVariantPtr {
        self.data.as_mut_ptr() as GDExtensionVariantPtr
    }

    /// Creates an owned empty Godot `Dictionary` inside a `VariantBuffer`.
    #[inline]
    pub unsafe fn new_dictionary() -> Self {
        let mut vb = Self::zeroed();
        variant_from_dictionary(vb.as_mut_ptr());
        vb
    }
}

/// Converts a Rust value representing a Godot `Dictionary` into an initialized
/// `GDExtensionVariantPtr` return slot without losing entries.
pub trait IntoGodotDictionary {
    unsafe fn write_to_dictionary_variant(self, r_dest: GDExtensionVariantPtr);
}

#[inline]
unsafe fn copy_or_empty_dictionary(src: GDExtensionConstVariantPtr, r_dest: GDExtensionVariantPtr) {
    if !src.is_null() {
        let vtype = variant_get_type(src);
        let copy_ptr = VARIANT_NEW_COPY.load(Ordering::Relaxed);
        if vtype == GDEXTENSION_VARIANT_TYPE_DICTIONARY && !copy_ptr.is_null() {
            let copy_fn: FnVariantNewCopy = std::mem::transmute(copy_ptr);
            copy_fn(r_dest, src);
            return;
        }
    }
    variant_from_dictionary(r_dest);
}

impl IntoGodotDictionary for VariantBuffer {
    #[inline]
    unsafe fn write_to_dictionary_variant(self, r_dest: GDExtensionVariantPtr) {
        copy_or_empty_dictionary(self.as_ptr(), r_dest);
    }
}

impl IntoGodotDictionary for &VariantBuffer {
    #[inline]
    unsafe fn write_to_dictionary_variant(self, r_dest: GDExtensionVariantPtr) {
        copy_or_empty_dictionary(self.as_ptr(), r_dest);
    }
}

impl IntoGodotDictionary for Option<VariantBuffer> {
    #[inline]
    unsafe fn write_to_dictionary_variant(self, r_dest: GDExtensionVariantPtr) {
        match self {
            Some(vb) => copy_or_empty_dictionary(vb.as_ptr(), r_dest),
            None => variant_from_dictionary(r_dest),
        }
    }
}

impl IntoGodotDictionary for GDExtensionVariantPtr {
    #[inline]
    unsafe fn write_to_dictionary_variant(self, r_dest: GDExtensionVariantPtr) {
        copy_or_empty_dictionary(self as GDExtensionConstVariantPtr, r_dest);
    }
}

impl IntoGodotDictionary for GDExtensionConstVariantPtr {
    #[inline]
    unsafe fn write_to_dictionary_variant(self, r_dest: GDExtensionVariantPtr) {
        copy_or_empty_dictionary(self, r_dest);
    }
}

impl IntoGodotDictionary for () {
    #[inline]
    unsafe fn write_to_dictionary_variant(self, r_dest: GDExtensionVariantPtr) {
        variant_from_dictionary(r_dest);
    }
}

impl IntoGodotDictionary for Vec<(String, VariantBuffer)> {
    #[inline]
    unsafe fn write_to_dictionary_variant(self, r_dest: GDExtensionVariantPtr) {
        variant_from_dictionary(r_dest);
        for (k, v) in self {
            dictionary_set(r_dest, &k, v.as_ptr());
        }
    }
}

impl<S: BuildHasher> IntoGodotDictionary for HashMap<String, VariantBuffer, S> {
    #[inline]
    unsafe fn write_to_dictionary_variant(self, r_dest: GDExtensionVariantPtr) {
        variant_from_dictionary(r_dest);
        for (k, v) in self {
            dictionary_set(r_dest, &k, v.as_ptr());
        }
    }
}

impl Drop for VariantBuffer {
    #[inline]
    fn drop(&mut self) {
        // Godot stores `Variant::Type` (0 == NIL) in the first 4 bytes.
        // Skipping NIL/already-destroyed buffers avoids redundant FFI calls.
        let vtype = unsafe { *(self.data.as_ptr() as *const u32) };
        if vtype != GDEXTENSION_VARIANT_TYPE_NIL {
            let destroy_ptr = VARIANT_DESTROY.load(Ordering::Relaxed);
            if !destroy_ptr.is_null() {
                let destroy_fn: FnVariantDestroy = unsafe { std::mem::transmute(destroy_ptr) };
                unsafe {
                    destroy_fn(self.data.as_mut_ptr() as *mut c_void);
                }
            }
        }
    }
}

static THREAD_COUNTER: AtomicU64 = AtomicU64::new(1);

#[inline(always)]
pub fn current_thread_id() -> u64 {
    thread_local! {
        static THREAD_ID: u64 = THREAD_COUNTER.fetch_add(1, Ordering::Relaxed);
    }
    THREAD_ID.with(|id| *id)
}

/// Low-overhead spinlock preserving a `Result` `.lock()` API for `RustNodeInstance::properties`.
pub struct FastLock<T> {
    locked: AtomicBool,
    data: UnsafeCell<T>,
}

unsafe impl<T: Send> Send for FastLock<T> {}
unsafe impl<T: Send> Sync for FastLock<T> {}

pub struct FastLockGuard<'a, T> {
    lock: &'a FastLock<T>,
}

impl<T> Deref for FastLockGuard<'_, T> {
    type Target = T;
    #[inline(always)]
    fn deref(&self) -> &T {
        unsafe { &*self.lock.data.get() }
    }
}

impl<T> DerefMut for FastLockGuard<'_, T> {
    #[inline(always)]
    fn deref_mut(&mut self) -> &mut T {
        unsafe { &mut *self.lock.data.get() }
    }
}

impl<T> Drop for FastLockGuard<'_, T> {
    #[inline(always)]
    fn drop(&mut self) {
        self.lock.locked.store(false, Ordering::Release);
    }
}

impl<T> FastLock<T> {
    #[inline]
    pub fn new(val: T) -> Self {
        Self {
            locked: AtomicBool::new(false),
            data: UnsafeCell::new(val),
        }
    }

    #[inline(always)]
    pub fn lock(&self) -> Result<FastLockGuard<'_, T>, std::convert::Infallible> {
        if self
            .locked
            .compare_exchange_weak(false, true, Ordering::Acquire, Ordering::Relaxed)
            .is_err()
        {
            while self
                .locked
                .compare_exchange_weak(false, true, Ordering::Acquire, Ordering::Relaxed)
                .is_err()
            {
                std::hint::spin_loop();
            }
        }
        Ok(FastLockGuard { lock: self })
    }
}

struct ThreadReadTracker {
    inline: [usize; 8],
    inline_len: usize,
    overflow: Vec<usize>,
}

impl ThreadReadTracker {
    const fn new() -> Self {
        Self {
            inline: [0; 8],
            inline_len: 0,
            overflow: Vec::new(),
        }
    }

    #[inline(always)]
    fn push(&mut self, addr: usize) {
        if self.inline_len < self.inline.len() {
            self.inline[self.inline_len] = addr;
            self.inline_len += 1;
        } else {
            self.overflow.push(addr);
        }
    }

    #[inline(always)]
    fn pop(&mut self, addr: usize) {
        if !self.overflow.is_empty() {
            if let Some(pos) = self.overflow.iter().rposition(|&x| x == addr) {
                self.overflow.swap_remove(pos);
                return;
            }
        }
        if self.inline_len > 0 && self.inline[self.inline_len - 1] == addr {
            self.inline_len -= 1;
            return;
        }
        for i in (0..self.inline_len).rev() {
            if self.inline[i] == addr {
                self.inline_len -= 1;
                self.inline[i] = self.inline[self.inline_len];
                return;
            }
        }
    }

    #[inline]
    fn contains(&self, addr: usize) -> bool {
        self.inline[..self.inline_len].contains(&addr) || self.overflow.contains(&addr)
    }
}

thread_local! {
    static THREAD_READ_TRACKER: std::cell::RefCell<ThreadReadTracker> =
        const { std::cell::RefCell::new(ThreadReadTracker::new()) };
}

#[inline(always)]
fn thread_read_tracker_push(addr: usize) {
    THREAD_READ_TRACKER.with(|t| t.borrow_mut().push(addr));
}

#[inline(always)]
fn thread_read_tracker_pop(addr: usize) {
    THREAD_READ_TRACKER.with(|t| t.borrow_mut().pop(addr));
}

#[inline]
fn thread_read_tracker_contains(addr: usize) -> bool {
    THREAD_READ_TRACKER.with(|t| t.borrow().contains(addr))
}

/// Zero-syscall borrow-checked lock for Godot node instances.
///
/// Supports concurrent/re-entrant shared reads (`with_ref` -> `&T`) and strictly
/// exclusive writes (`with_lock` -> `&mut T`) packed into a single `AtomicU64`:
/// - `0`: unlocked
/// - `WRITE_BIT | tid`: exclusive `&mut T` held by thread `tid`
/// - `(tid << 32) | count`: shared `&T` held solely by thread `tid` (`count >= 1`)
/// - `count`: shared `&T` held across multiple threads (`count >= 1`, upper bits == 0)
///
/// Same-thread aliasing attempts (`with_lock` inside `with_lock`, `with_ref` inside
/// `with_lock`, or `with_lock` inside `with_ref`, even under concurrent multi-threaded reads)
/// panic immediately like `RefCell` instead of handing out aliased `&mut T` (UB under LLVM
/// `noalias`) or deadlocking.
pub struct ReentrantMutex<T> {
    state: AtomicU64,
    data: UnsafeCell<T>,
}

unsafe impl<T: Send> Send for ReentrantMutex<T> {}
unsafe impl<T: Send + Sync> Sync for ReentrantMutex<T> {}

impl<T> ReentrantMutex<T> {
    const WRITE_BIT: u64 = 1u64 << 63;
    const COUNT_MASK: u64 = 0xFFFF_FFFF;
    const TID_MASK: u64 = 0x7FFF_FFFF;

    #[inline(always)]
    fn normalized_tid() -> u64 {
        let raw = current_thread_id() & Self::TID_MASK;
        if raw == 0 { 1 } else { raw }
    }

    #[inline(always)]
    fn lock_addr(&self) -> usize {
        self as *const Self as usize
    }

    pub fn new(val: T) -> Self {
        Self {
            state: AtomicU64::new(0),
            data: UnsafeCell::new(val),
        }
    }

    /// Acquires exclusive `&mut T` access, panicking on same-thread re-entrant aliasing.
    #[inline(always)]
    pub fn with_lock<R>(&self, f: impl FnOnce(&mut T) -> R) -> R {
        let tid = Self::normalized_tid();
        let write_state = Self::WRITE_BIT | tid;

        if self
            .state
            .compare_exchange(0, write_state, Ordering::Acquire, Ordering::Relaxed)
            .is_err()
        {
            let addr = self.lock_addr();
            loop {
                let cur = self.state.load(Ordering::Relaxed);
                if cur == 0 {
                    if self
                        .state
                        .compare_exchange_weak(0, write_state, Ordering::Acquire, Ordering::Relaxed)
                        .is_ok()
                    {
                        break;
                    }
                } else if (cur & Self::WRITE_BIT) != 0 {
                    if (cur & !Self::WRITE_BIT) == tid {
                        panic!(
                            "ReentrantMutex::with_lock: overlapping exclusive (&mut) borrow on thread {} — release the lock before calling back into Godot",
                            tid
                        );
                    }
                } else if (cur >> 32) == tid || thread_read_tracker_contains(addr) {
                    panic!(
                        "ReentrantMutex::with_lock: cannot acquire exclusive (&mut) borrow while thread {} holds a shared (&) borrow",
                        tid
                    );
                }
                std::hint::spin_loop();
            }
        }

        struct WriteGuard<'a, T> {
            mutex: &'a ReentrantMutex<T>,
        }

        impl<'a, T> Drop for WriteGuard<'a, T> {
            #[inline(always)]
            fn drop(&mut self) {
                self.mutex.state.store(0, Ordering::Release);
            }
        }

        let _guard = WriteGuard { mutex: self };
        f(unsafe { &mut *self.data.get() })
    }

    /// Non-panicking exclusive `&mut T` access: returns `None` if the current thread
    /// already holds an active borrow on this instance.
    #[inline]
    pub fn try_with_lock<R>(&self, f: impl FnOnce(&mut T) -> R) -> Option<R> {
        let tid = Self::normalized_tid();
        let write_state = Self::WRITE_BIT | tid;
        let addr = self.lock_addr();

        loop {
            let cur = self.state.load(Ordering::Relaxed);
            if cur == 0 {
                if self
                    .state
                    .compare_exchange_weak(0, write_state, Ordering::Acquire, Ordering::Relaxed)
                    .is_ok()
                {
                    break;
                }
            } else if (cur & Self::WRITE_BIT) != 0 {
                if (cur & !Self::WRITE_BIT) == tid {
                    return None;
                }
            } else if (cur >> 32) == tid || thread_read_tracker_contains(addr) {
                return None;
            }
            std::hint::spin_loop();
        }

        struct WriteGuard<'a, T> {
            mutex: &'a ReentrantMutex<T>,
        }

        impl<'a, T> Drop for WriteGuard<'a, T> {
            #[inline(always)]
            fn drop(&mut self) {
                self.mutex.state.store(0, Ordering::Release);
            }
        }

        let _guard = WriteGuard { mutex: self };
        Some(f(unsafe { &mut *self.data.get() }))
    }

    /// Acquires shared `&T` access. Multiple concurrent and nested `with_ref` calls are allowed,
    /// while re-entering `with_ref` while the same thread holds `with_lock` panics instead of aliasing.
    #[inline(always)]
    pub fn with_ref<R>(&self, f: impl FnOnce(&T) -> R) -> R {
        let tid = Self::normalized_tid();
        let fast_read_state = (tid << 32) | 1;

        if self
            .state
            .compare_exchange(0, fast_read_state, Ordering::Acquire, Ordering::Relaxed)
            .is_err()
        {
            loop {
                let cur = self.state.load(Ordering::Relaxed);
                if cur == 0 {
                    if self
                        .state
                        .compare_exchange_weak(0, fast_read_state, Ordering::Acquire, Ordering::Relaxed)
                        .is_ok()
                    {
                        break;
                    }
                } else if (cur & Self::WRITE_BIT) != 0 {
                    if (cur & !Self::WRITE_BIT) == tid {
                        panic!(
                            "ReentrantMutex::with_ref: cannot acquire shared (&) borrow while thread {} holds an exclusive (&mut) borrow",
                            tid
                        );
                    }
                    std::hint::spin_loop();
                } else {
                    let count = cur & Self::COUNT_MASK;
                    assert!(count < Self::COUNT_MASK, "ReentrantMutex shared reader count overflow");
                    let owner = cur >> 32;
                    let next = if owner == tid {
                        (tid << 32) | (count + 1)
                    } else {
                        count + 1
                    };
                    if self
                        .state
                        .compare_exchange_weak(cur, next, Ordering::Acquire, Ordering::Relaxed)
                        .is_ok()
                    {
                        break;
                    }
                }
            }
        }

        let addr = self.lock_addr();
        thread_read_tracker_push(addr);

        struct ReadGuard<'a, T> {
            mutex: &'a ReentrantMutex<T>,
            addr: usize,
        }

        impl<'a, T> Drop for ReadGuard<'a, T> {
            #[inline(always)]
            fn drop(&mut self) {
                thread_read_tracker_pop(self.addr);
                loop {
                    let cur = self.mutex.state.load(Ordering::Relaxed);
                    let count = cur & ReentrantMutex::<T>::COUNT_MASK;
                    let next = if count <= 1 { 0 } else { cur - 1 };
                    if self
                        .mutex
                        .state
                        .compare_exchange_weak(cur, next, Ordering::Release, Ordering::Relaxed)
                        .is_ok()
                    {
                        break;
                    }
                }
            }
        }

        let _guard = ReadGuard { mutex: self, addr };
        f(unsafe { &*self.data.get() })
    }

    /// Non-panicking shared `&T` access: returns `None` if the current thread holds `with_lock`.
    #[inline]
    pub fn try_with_ref<R>(&self, f: impl FnOnce(&T) -> R) -> Option<R> {
        let tid = Self::normalized_tid();
        let fast_read_state = (tid << 32) | 1;

        loop {
            let cur = self.state.load(Ordering::Relaxed);
            if cur == 0 {
                if self
                    .state
                    .compare_exchange_weak(0, fast_read_state, Ordering::Acquire, Ordering::Relaxed)
                    .is_ok()
                {
                    break;
                }
            } else if (cur & Self::WRITE_BIT) != 0 {
                if (cur & !Self::WRITE_BIT) == tid {
                    return None;
                }
                std::hint::spin_loop();
            } else {
                let count = cur & Self::COUNT_MASK;
                assert!(count < Self::COUNT_MASK, "ReentrantMutex shared reader count overflow");
                let owner = cur >> 32;
                let next = if owner == tid {
                    (tid << 32) | (count + 1)
                } else {
                    count + 1
                };
                if self
                    .state
                    .compare_exchange_weak(cur, next, Ordering::Acquire, Ordering::Relaxed)
                    .is_ok()
                {
                    break;
                }
            }
        }

        let addr = self.lock_addr();
        thread_read_tracker_push(addr);

        struct ReadGuard<'a, T> {
            mutex: &'a ReentrantMutex<T>,
            addr: usize,
        }

        impl<'a, T> Drop for ReadGuard<'a, T> {
            #[inline(always)]
            fn drop(&mut self) {
                thread_read_tracker_pop(self.addr);
                loop {
                    let cur = self.mutex.state.load(Ordering::Relaxed);
                    let count = cur & ReentrantMutex::<T>::COUNT_MASK;
                    let next = if count <= 1 { 0 } else { cur - 1 };
                    if self
                        .mutex
                        .state
                        .compare_exchange_weak(cur, next, Ordering::Release, Ordering::Relaxed)
                        .is_ok()
                    {
                        break;
                    }
                }
            }
        }

        let _guard = ReadGuard { mutex: self, addr };
        Some(f(unsafe { &*self.data.get() }))
    }
}

pub struct RustNodeInstance {
    pub godot_object: GDExtensionObjectPtr,
    pub class_name: &'static str,
    pub class_desc: *const RustClassDescriptor,
    pub properties: FastLock<FxHashMap<usize, VariantBuffer>>,
    pub user_data: ReentrantMutex<Option<Box<dyn std::any::Any + Send + Sync>>>,
}

static RUST_BINDING_FALLBACK_TOKEN: u8 = 0;
static NOOP_INSTANCE_BINDING_CALLBACKS: GDExtensionInstanceBindingCallbacks = GDExtensionInstanceBindingCallbacks {
    create_callback: None,
    free_callback: None,
    reference_callback: None,
};

#[inline(always)]
fn rust_binding_token() -> *mut c_void {
    let tok = LIBRARY_TOKEN.load(Ordering::Relaxed);
    if !tok.is_null() {
        tok as *mut c_void
    } else {
        &RUST_BINDING_FALLBACK_TOKEN as *const u8 as *mut c_void
    }
}

#[inline(always)]
pub unsafe fn get_rust_instance(object: GDExtensionObjectPtr) -> Option<*mut RustNodeInstance> {
    if object.is_null() {
        return None;
    }
    let get_binding_ptr = OBJECT_GET_INSTANCE_BINDING.load(Ordering::Relaxed);
    if get_binding_ptr.is_null() {
        return None;
    }
    let get_binding_fn: FnObjectGetInstanceBinding = std::mem::transmute(get_binding_ptr);
    let ptr = get_binding_fn(object, rust_binding_token(), std::ptr::null());
    if ptr.is_null() {
        None
    } else {
        Some(ptr as *mut RustNodeInstance)
    }
}

pub unsafe fn resolve_node_path_from_variant(node_obj: GDExtensionObjectPtr, path_var: GDExtensionConstVariantPtr) -> GDExtensionObjectPtr {
    node_get_node_or_null(node_obj, path_var)
}

pub type InstanceFactory = fn(godot_object: GDExtensionObjectPtr, class_name: &'static str) -> Option<Box<dyn std::any::Any + Send + Sync>>;
pub type NotificationHook = fn(instance: &RustNodeInstance, what: i32);
pub type PropertySetHook = fn(instance: &RustNodeInstance, name_key: usize, value: GDExtensionConstVariantPtr) -> bool;
pub type PropertyGetHook = fn(instance: &RustNodeInstance, name_key: usize, ret: GDExtensionVariantPtr) -> bool;

static EMPTY_NOTIFICATION_HOOKS: [NotificationHook; 0] = [];
static NOTIFICATION_HOOKS_WRITER: Mutex<Vec<NotificationHook>> = Mutex::new(Vec::new());
static NOTIFICATION_HOOKS_PTR: AtomicPtr<NotificationHook> = AtomicPtr::new(EMPTY_NOTIFICATION_HOOKS.as_ptr() as *mut NotificationHook);
static NOTIFICATION_HOOKS_LEN: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);
static HAS_NOTIFICATION_HOOKS: AtomicBool = AtomicBool::new(false);

static EMPTY_PROPERTY_SET_HOOKS: [PropertySetHook; 0] = [];
static PROPERTY_SET_HOOKS_WRITER: Mutex<Vec<PropertySetHook>> = Mutex::new(Vec::new());
static PROPERTY_SET_HOOKS_PTR: AtomicPtr<PropertySetHook> = AtomicPtr::new(EMPTY_PROPERTY_SET_HOOKS.as_ptr() as *mut PropertySetHook);
static PROPERTY_SET_HOOKS_LEN: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);
static HAS_PROPERTY_SET_HOOKS: AtomicBool = AtomicBool::new(false);

static EMPTY_PROPERTY_GET_HOOKS: [PropertyGetHook; 0] = [];
static PROPERTY_GET_HOOKS_WRITER: Mutex<Vec<PropertyGetHook>> = Mutex::new(Vec::new());
static PROPERTY_GET_HOOKS_PTR: AtomicPtr<PropertyGetHook> = AtomicPtr::new(EMPTY_PROPERTY_GET_HOOKS.as_ptr() as *mut PropertyGetHook);
static PROPERTY_GET_HOOKS_LEN: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);
static HAS_PROPERTY_GET_HOOKS: AtomicBool = AtomicBool::new(false);

static EMPTY_INSTANCE_FACTORIES: [InstanceFactory; 0] = [];
static INSTANCE_FACTORIES_WRITER: Mutex<Vec<InstanceFactory>> = Mutex::new(Vec::new());
static INSTANCE_FACTORIES_PTR: AtomicPtr<InstanceFactory> = AtomicPtr::new(EMPTY_INSTANCE_FACTORIES.as_ptr() as *mut InstanceFactory);
static INSTANCE_FACTORIES_LEN: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);

#[inline(always)]
unsafe fn load_snapshot_slice<T: 'static>(
    ptr_slot: &AtomicPtr<T>,
    len_slot: &std::sync::atomic::AtomicUsize,
) -> &'static [T] {
    let len = len_slot.load(Ordering::Acquire);
    if len == 0 {
        return &[];
    }
    let ptr = ptr_slot.load(Ordering::Relaxed);
    if ptr.is_null() {
        return &[];
    }
    std::slice::from_raw_parts(ptr, len)
}

unsafe fn push_snapshot_item<T: Copy + 'static>(
    writer: &Mutex<Vec<T>>,
    ptr_slot: &AtomicPtr<T>,
    len_slot: &std::sync::atomic::AtomicUsize,
    flag_slot: Option<&AtomicBool>,
    item: T,
) {
    if let Ok(mut list) = writer.lock() {
        list.push(item);
        let leaked: &'static mut [T] = Box::leak(list.clone().into_boxed_slice());
        ptr_slot.store(leaked.as_mut_ptr(), Ordering::Release);
        len_slot.store(leaked.len(), Ordering::Release);
        if let Some(flag) = flag_slot {
            flag.store(true, Ordering::Release);
        }
    }
}

pub fn register_instance_factory(factory: InstanceFactory) {
    unsafe {
        push_snapshot_item(
            &INSTANCE_FACTORIES_WRITER,
            &INSTANCE_FACTORIES_PTR,
            &INSTANCE_FACTORIES_LEN,
            None,
            factory,
        );
    }
}

pub fn register_notification_hook(hook: NotificationHook) {
    unsafe {
        push_snapshot_item(
            &NOTIFICATION_HOOKS_WRITER,
            &NOTIFICATION_HOOKS_PTR,
            &NOTIFICATION_HOOKS_LEN,
            Some(&HAS_NOTIFICATION_HOOKS),
            hook,
        );
    }
}

pub fn register_property_set_hook(hook: PropertySetHook) {
    unsafe {
        push_snapshot_item(
            &PROPERTY_SET_HOOKS_WRITER,
            &PROPERTY_SET_HOOKS_PTR,
            &PROPERTY_SET_HOOKS_LEN,
            Some(&HAS_PROPERTY_SET_HOOKS),
            hook,
        );
    }
}

pub fn register_property_get_hook(hook: PropertyGetHook) {
    unsafe {
        push_snapshot_item(
            &PROPERTY_GET_HOOKS_WRITER,
            &PROPERTY_GET_HOOKS_PTR,
            &PROPERTY_GET_HOOKS_LEN,
            Some(&HAS_PROPERTY_GET_HOOKS),
            hook,
        );
    }
}

pub type UserDataDowncastHook = fn(&mut (dyn std::any::Any + Send + Sync), std::any::TypeId) -> Option<*mut ()>;
pub type UserDataDowncastRefHook = fn(&(dyn std::any::Any + Send + Sync), std::any::TypeId) -> Option<*const ()>;

pub static USER_DATA_DOWNCAST_HOOK: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());
pub static USER_DATA_DOWNCAST_REF_HOOK: AtomicPtr<()> = AtomicPtr::new(std::ptr::null_mut());

pub fn set_user_data_downcast_hooks(mut_hook: UserDataDowncastHook, ref_hook: UserDataDowncastRefHook) {
    USER_DATA_DOWNCAST_HOOK.store(mut_hook as *mut (), Ordering::Release);
    USER_DATA_DOWNCAST_REF_HOOK.store(ref_hook as *mut (), Ordering::Release);
}

pub const NOTIFICATION_PREDELETE: i32 = 1;
pub const NOTIFICATION_ENTER_TREE: i32 = 10;
pub const NOTIFICATION_EXIT_TREE: i32 = 11;
pub const NOTIFICATION_READY: i32 = 13;
pub const NOTIFICATION_PHYSICS_PROCESS: i32 = 16;
pub const NOTIFICATION_PROCESS: i32 = 17;
pub const NOTIFICATION_TRANSFORM_CHANGED: i32 = 2000;

#[derive(Clone, Copy)]
pub struct ClassRuntimeHandlers {
    pub factory: fn(GDExtensionObjectPtr) -> Box<dyn std::any::Any + Send + Sync>,
    pub on_notification: Option<fn(&RustNodeInstance, i32)>,
    pub resolve_virtual: fn(&str) -> Option<GDExtensionClassCallVirtual>,
    pub on_property_set: Option<fn(&RustNodeInstance, usize, GDExtensionConstVariantPtr) -> bool>,
}

#[derive(Clone, Copy)]
struct ParentEdge {
    parent_id: std::any::TypeId,
    cast_mut: &'static (dyn Fn(*mut ()) -> *mut () + Send + Sync),
    cast_ref: &'static (dyn Fn(*const ()) -> *const () + Send + Sync),
}

static CLASS_HANDLERS: LazyLock<Mutex<FxHashMap<&'static str, ClassRuntimeHandlers>>> =
    LazyLock::new(|| Mutex::new(FxHashMap::default()));
static CLASS_PARENTS: LazyLock<Mutex<FxHashMap<&'static str, &'static str>>> =
    LazyLock::new(|| Mutex::new(FxHashMap::default()));
static CLASS_PARENTS_SNAPSHOT: AtomicPtr<FxHashMap<&'static str, &'static str>> =
    AtomicPtr::new(std::ptr::null_mut());
static PARENT_EDGES_WRITER: LazyLock<Mutex<FxHashMap<std::any::TypeId, ParentEdge>>> =
    LazyLock::new(|| Mutex::new(FxHashMap::default()));
static PARENT_EDGES_SNAPSHOT: AtomicPtr<FxHashMap<std::any::TypeId, ParentEdge>> =
    AtomicPtr::new(std::ptr::null_mut());

#[derive(Default)]
struct __DefaultSentinel;
impl GodotRustClass for __DefaultSentinel {
    const CLASS_NAME: &'static str = "";
    fn register_class(_library: GDExtensionClassLibraryPtr) {}
}

/// Trait implemented by every Godot-exposed Rust class.
/// Eliminates all manual factories, notification switches, property hooks, and downcast lists in `lib.rs`.
pub trait GodotRustClass: Default + Send + Sync + 'static {
    const CLASS_NAME: &'static str;
    const DOC_XML: &'static str = "";
    const HAS_NOTIFICATIONS: bool = true;
    const HAS_PROPERTY_SET: bool = true;

    fn register_class(library: GDExtensionClassLibraryPtr);

    /// Optional per-instance initialization hook invoked during `rust_create_instance`
    /// right after the base Godot object is constructed. Override this to configure base
    /// Godot properties (e.g. `RigidBody3D` contact monitoring) without hardcoding
    /// class-specific logic in `godot_ffi.rs`.
    unsafe fn on_create(_godot_object: GDExtensionObjectPtr) -> Self {
        Self::default()
    }

    /// Automatically chained along Rust inheritance by `rust_class_notification`
    /// (Base -> Derived when `reversed == 0`, Derived -> Base when `reversed != 0`).
    fn on_notification(_instance: &RustNodeInstance, _what: i32) {}

    /// Automatically walked up the Rust inheritance chain by `rust_class_get_virtual`.
    fn resolve_virtual(_method_name: &str) -> Option<GDExtensionClassCallVirtual> {
        None
    }

    /// Optional fallback hook for `bind_prop`-backed properties (walked up the inheritance chain).
    fn on_property_set(
        _instance: &RustNodeInstance,
        _key: usize,
        _value: GDExtensionConstVariantPtr,
    ) -> bool {
        false
    }
}

/// Registers a `GodotRustClass` into runtime handler tables and Godot's ClassDB.
pub unsafe fn register_rust_class<T: GodotRustClass>(library: GDExtensionClassLibraryPtr) {
    let notif_fn = T::on_notification as fn(&RustNodeInstance, i32);
    let sentinel_notif = __DefaultSentinel::on_notification as fn(&RustNodeInstance, i32);
    let prop_set_fn = T::on_property_set as fn(&RustNodeInstance, usize, GDExtensionConstVariantPtr) -> bool;
    let sentinel_prop_set = __DefaultSentinel::on_property_set as fn(&RustNodeInstance, usize, GDExtensionConstVariantPtr) -> bool;

    #[allow(unpredictable_function_pointer_comparisons)]
    let on_notification = if T::HAS_NOTIFICATIONS && (notif_fn as *const () as usize) != (sentinel_notif as *const () as usize) {
        Some(notif_fn)
    } else {
        None
    };

    #[allow(unpredictable_function_pointer_comparisons)]
    let on_property_set = if T::HAS_PROPERTY_SET && (prop_set_fn as *const () as usize) != (sentinel_prop_set as *const () as usize) {
        Some(prop_set_fn)
    } else {
        None
    };

    if let Ok(mut map) = CLASS_HANDLERS.lock() {
        map.insert(
            T::CLASS_NAME,
            ClassRuntimeHandlers {
                factory: |obj| Box::new(unsafe { T::on_create(obj) }),
                on_notification,
                resolve_virtual: T::resolve_virtual,
                on_property_set,
            },
        );
    }
    if !T::DOC_XML.is_empty() {
        register_class_doc_xml(T::DOC_XML);
    }
    T::register_class(library);
}

/// Registers a direct `Child -> Parent` upcast edge. Transitive chains
/// (e.g. FGCFisterMovement -> FGMovementComponent -> FGComponent) resolve automatically.
pub fn register_parent_cast<Child: 'static, Parent: 'static>(
    to_parent_mut: impl Fn(&mut Child) -> &mut Parent + Send + Sync + 'static,
    to_parent_ref: impl Fn(&Child) -> &Parent + Send + Sync + 'static,
) {
    let cast_mut: &'static (dyn Fn(*mut ()) -> *mut () + Send + Sync) =
        Box::leak(Box::new(move |ptr: *mut ()| {
            let child = unsafe { &mut *(ptr as *mut Child) };
            to_parent_mut(child) as *mut Parent as *mut ()
        }));
    let cast_ref: &'static (dyn Fn(*const ()) -> *const () + Send + Sync) =
        Box::leak(Box::new(move |ptr: *const ()| {
            let child = unsafe { &*(ptr as *const Child) };
            to_parent_ref(child) as *const Parent as *const ()
        }));
    if let Ok(mut map) = PARENT_EDGES_WRITER.lock() {
        map.insert(
            std::any::TypeId::of::<Child>(),
            ParentEdge {
                parent_id: std::any::TypeId::of::<Parent>(),
                cast_mut,
                cast_ref,
            },
        );
        let snapshot: &'static FxHashMap<std::any::TypeId, ParentEdge> = Box::leak(Box::new(map.clone()));
        PARENT_EDGES_SNAPSHOT.store(snapshot as *const _ as *mut _, Ordering::Release);
    }
}

/// Checks class inheritance in Rust using the lock-free parent snapshot published by `make_class`.
pub fn is_rust_subclass_of(class_name: &str, target_class: &str) -> bool {
    if class_name == target_class {
        return true;
    }
    let snap_ptr = CLASS_PARENTS_SNAPSHOT.load(Ordering::Acquire);
    let walk = |map: &FxHashMap<&'static str, &'static str>, mut cur: &str| -> bool {
        let mut depth = 0;
        while let Some(&parent) = map.get(cur) {
            if parent == target_class {
                return true;
            }
            cur = parent;
            depth += 1;
            if depth > 32 {
                break;
            }
        }
        false
    };
    if !snap_ptr.is_null() {
        return unsafe { walk(&*snap_ptr, class_name) };
    }
    if let Ok(map) = CLASS_PARENTS.lock() {
        return walk(&map, class_name);
    }
    false
}

#[inline(always)]
pub fn upcast_user_data_mut(
    boxed: &mut (dyn std::any::Any + Send + Sync),
    target: std::any::TypeId,
) -> Option<*mut ()> {
    let mut cur_type = (&*boxed).type_id();
    let mut cur_ptr = (boxed as *mut (dyn std::any::Any + Send + Sync)) as *mut ();
    if cur_type == target {
        return Some(cur_ptr);
    }
    let snap_ptr = PARENT_EDGES_SNAPSHOT.load(Ordering::Acquire);
    if snap_ptr.is_null() {
        return None;
    }
    let map = unsafe { &*snap_ptr };
    let mut depth = 0;
    while cur_type != target {
        let edge = map.get(&cur_type)?;
        cur_ptr = (edge.cast_mut)(cur_ptr);
        cur_type = edge.parent_id;
        depth += 1;
        if depth > 32 {
            return None;
        }
    }
    Some(cur_ptr)
}

#[inline(always)]
pub fn upcast_user_data_ref(
    boxed: &(dyn std::any::Any + Send + Sync),
    target: std::any::TypeId,
) -> Option<*const ()> {
    let mut cur_type = boxed.type_id();
    let mut cur_ptr = (boxed as *const (dyn std::any::Any + Send + Sync)) as *const ();
    if cur_type == target {
        return Some(cur_ptr);
    }
    let snap_ptr = PARENT_EDGES_SNAPSHOT.load(Ordering::Acquire);
    if snap_ptr.is_null() {
        return None;
    }
    let map = unsafe { &*snap_ptr };
    let mut depth = 0;
    while cur_type != target {
        let edge = map.get(&cur_type)?;
        cur_ptr = (edge.cast_ref)(cur_ptr);
        cur_type = edge.parent_id;
        depth += 1;
        if depth > 32 {
            return None;
        }
    }
    Some(cur_ptr)
}

#[inline(always)]
unsafe fn dispatch_class_property_set(
    rust_inst: &RustNodeInstance,
    key: usize,
    value: GDExtensionConstVariantPtr,
) -> bool {
    if rust_inst.class_desc.is_null() {
        return false;
    }
    let chain = (*rust_inst.class_desc).prop_set_chain;
    let mut handled = false;
    for &cb in chain {
        if cb(rust_inst, key, value) {
            handled = true;
        }
    }
    handled
}

#[inline(always)]
pub fn get_user_data_downcast_hook() -> Option<UserDataDowncastHook> {
    let ptr = USER_DATA_DOWNCAST_HOOK.load(Ordering::Relaxed);
    if !ptr.is_null() {
        Some(unsafe { std::mem::transmute(ptr) })
    } else {
        Some(upcast_user_data_mut)
    }
}

#[inline(always)]
pub fn get_user_data_downcast_ref_hook() -> Option<UserDataDowncastRefHook> {
    let ptr = USER_DATA_DOWNCAST_REF_HOOK.load(Ordering::Relaxed);
    if !ptr.is_null() {
        Some(unsafe { std::mem::transmute(ptr) })
    } else {
        Some(upcast_user_data_ref)
    }
}

pub unsafe fn with_rust_user_data<T: 'static, R>(
    object: GDExtensionObjectPtr,
    f: impl FnOnce(&mut T) -> R,
) -> Option<R> {
    if let Some(inst) = get_rust_instance(object) {
        return (*inst).user_data.with_lock(|ud| {
            if let Some(ref mut boxed) = *ud {
                if let Some(val) = (**boxed).downcast_mut::<T>() {
                    return Some(f(val));
                }
                if let Some(hook) = get_user_data_downcast_hook() {
                    if let Some(ptr) = hook(&mut **boxed, std::any::TypeId::of::<T>()) {
                        let typed_ref = &mut *(ptr as *mut T);
                        return Some(f(typed_ref));
                    }
                }
            }
            None
        });
    }
    None
}

pub unsafe fn get_rust_user_data_ref<T: 'static, R>(
    object: GDExtensionObjectPtr,
    f: impl FnOnce(&T) -> R,
) -> Option<R> {
    if let Some(inst) = get_rust_instance(object) {
        return (*inst).user_data.with_ref(|ud| {
            if let Some(ref boxed) = *ud {
                if let Some(val) = (**boxed).downcast_ref::<T>() {
                    return Some(f(val));
                }
                if let Some(hook) = get_user_data_downcast_ref_hook() {
                    if let Some(ptr) = hook(&**boxed, std::any::TypeId::of::<T>()) {
                        let typed_ref = &*(ptr as *const T);
                        return Some(f(typed_ref));
                    }
                }
            }
            None
        });
    }
    None
}

pub unsafe extern "C" fn rust_class_set(
    instance: GDExtensionClassInstancePtr,
    name: GDExtensionConstStringNamePtr,
    value: GDExtensionConstVariantPtr,
) -> GDExtensionBool {
    if instance.is_null() || name.is_null() || value.is_null() {
        return 0;
    }
    let rust_inst = &*(instance as *const RustNodeInstance);
    let key = *(name as *const usize);

    if dispatch_class_property_set(rust_inst, key, value) {
        return 1;
    }

    if HAS_PROPERTY_SET_HOOKS.load(Ordering::Relaxed) {
        for hook in load_snapshot_slice(&PROPERTY_SET_HOOKS_PTR, &PROPERTY_SET_HOOKS_LEN) {
            if hook(rust_inst, key, value) {
                return 1;
            }
        }
    }

    0
}

pub unsafe extern "C" fn rust_class_get(
    instance: GDExtensionClassInstancePtr,
    name: GDExtensionConstStringNamePtr,
    ret: GDExtensionVariantPtr,
) -> GDExtensionBool {
    if instance.is_null() || name.is_null() || ret.is_null() {
        return 0;
    }
    let rust_inst = &*(instance as *const RustNodeInstance);
    let key = *(name as *const usize);

    if HAS_PROPERTY_GET_HOOKS.load(Ordering::Relaxed) {
        for hook in load_snapshot_slice(&PROPERTY_GET_HOOKS_PTR, &PROPERTY_GET_HOOKS_LEN) {
            if hook(rust_inst, key, ret) {
                return 1;
            }
        }
    }

    0
}

#[inline]
unsafe fn create_user_data_for_descriptor(
    desc: &RustClassDescriptor,
    godot_object: GDExtensionObjectPtr,
) -> Option<Box<dyn std::any::Any + Send + Sync>> {
    if let Some(factory) = desc.factory {
        return Some(factory(godot_object));
    }
    for factory in load_snapshot_slice(&INSTANCE_FACTORIES_PTR, &INSTANCE_FACTORIES_LEN) {
        if let Some(ud) = factory(godot_object, desc.name) {
            return Some(ud);
        }
    }
    None
}

pub unsafe extern "C" fn rust_create_instance(
    class_userdata: *mut c_void,
    _notify_postinitialize: GDExtensionBool,
) -> GDExtensionObjectPtr {
    let desc = &*(class_userdata as *const RustClassDescriptor);
    let construct_ptr = CLASSDB_CONSTRUCT_OBJECT.load(Ordering::Relaxed);
    let set_inst_ptr = OBJECT_SET_INSTANCE.load(Ordering::Relaxed);
    if construct_ptr.is_null() || set_inst_ptr.is_null() {
        return std::ptr::null_mut();
    }
    let construct_fn: FnClassdbConstructObject = std::mem::transmute(construct_ptr);
    let set_inst_fn: FnObjectSetInstance = std::mem::transmute(set_inst_ptr);

    let godot_object = construct_fn(&desc.base_sn as *const _ as *const c_void);
    if godot_object.is_null() {
        return std::ptr::null_mut();
    }

    let user_data = create_user_data_for_descriptor(desc, godot_object);

    let rust_instance = Box::into_raw(Box::new(RustNodeInstance {
        godot_object,
        class_name: desc.name,
        class_desc: desc as *const RustClassDescriptor,
        properties: FastLock::new(FxHashMap::default()),
        user_data: ReentrantMutex::new(user_data),
    }));

    let set_binding_ptr = OBJECT_SET_INSTANCE_BINDING.load(Ordering::Relaxed);
    if !set_binding_ptr.is_null() {
        let set_binding_fn: FnObjectSetInstanceBinding = std::mem::transmute(set_binding_ptr);
        set_binding_fn(
            godot_object,
            rust_binding_token(),
            rust_instance as *mut c_void,
            &NOOP_INSTANCE_BINDING_CALLBACKS,
        );
    }

    set_inst_fn(
        godot_object,
        &desc.class_sn as *const _ as *const c_void,
        rust_instance as *mut c_void,
    );

    godot_object
}

pub unsafe extern "C" fn rust_free_instance(
    _class_userdata: *mut c_void,
    instance: GDExtensionClassInstancePtr,
) {
    if !instance.is_null() {
        let rust_inst = Box::from_raw(instance as *mut RustNodeInstance);
        if !rust_inst.godot_object.is_null() {
            let free_binding_ptr = OBJECT_FREE_INSTANCE_BINDING.load(Ordering::Relaxed);
            if !free_binding_ptr.is_null() {
                let free_binding_fn: FnObjectFreeInstanceBinding = std::mem::transmute(free_binding_ptr);
                free_binding_fn(rust_inst.godot_object, rust_binding_token());
            }
        }
        drop(rust_inst);
    }
}

pub unsafe extern "C" fn rust_recreate_instance(
    class_userdata: *mut c_void,
    object: GDExtensionObjectPtr,
) -> GDExtensionClassInstancePtr {
    let desc = &*(class_userdata as *const RustClassDescriptor);
    let set_inst_ptr = OBJECT_SET_INSTANCE.load(Ordering::Relaxed);
    if set_inst_ptr.is_null() || object.is_null() {
        return std::ptr::null_mut();
    }
    let set_inst_fn: FnObjectSetInstance = std::mem::transmute(set_inst_ptr);

    let user_data = create_user_data_for_descriptor(desc, object);

    let rust_instance = Box::into_raw(Box::new(RustNodeInstance {
        godot_object: object,
        class_name: desc.name,
        class_desc: desc as *const RustClassDescriptor,
        properties: FastLock::new(FxHashMap::default()),
        user_data: ReentrantMutex::new(user_data),
    }));

    let set_binding_ptr = OBJECT_SET_INSTANCE_BINDING.load(Ordering::Relaxed);
    if !set_binding_ptr.is_null() {
        let set_binding_fn: FnObjectSetInstanceBinding = std::mem::transmute(set_binding_ptr);
        set_binding_fn(
            object,
            rust_binding_token(),
            rust_instance as *mut c_void,
            &NOOP_INSTANCE_BINDING_CALLBACKS,
        );
    }

    set_inst_fn(
        object,
        &desc.class_sn as *const _ as *const c_void,
        rust_instance as *mut c_void,
    );

    rust_instance as GDExtensionClassInstancePtr
}



pub unsafe fn register_method(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    method_name: &'static str,
    call_func: GDExtensionClassMethodCall,
    method_flags: u32,
    has_return: bool,
    return_type: u32,
    return_class: Option<&'static str>,
    args: &'static [(u32, &'static str)],
) {
    register_method_full(
        library, class_sn, method_name, call_func, None,
        method_flags, has_return, return_type, return_class, args,
    );
}

struct DefaultArgsBridgeData {
    call_func: GDExtensionClassMethodCall,
    total_arg_count: usize,
    default_variants: Box<[VariantBuffer]>,
}

struct PtrcallBridgeData {
    call_func: GDExtensionClassMethodCall,
    orig_userdata: *mut c_void,
    arg_types: &'static [u32],
    has_return: bool,
    return_type: u32,
    default_variants: Box<[VariantBuffer]>,
}

unsafe fn clone_default_variants(default_args: &[GDExtensionVariantPtr]) -> Box<[VariantBuffer]> {
    let mut out = Vec::with_capacity(default_args.len());
    for &p in default_args {
        let mut vb = VariantBuffer::zeroed();
        if p.is_null() {
            variant_new_nil(vb.data.as_mut_ptr() as *mut c_void);
        } else {
            variant_copy(vb.data.as_mut_ptr() as *mut c_void, p);
        }
        out.push(vb);
    }
    out.into_boxed_slice()
}

unsafe fn invoke_call_with_defaults(
    call_func: GDExtensionClassMethodCall,
    orig_userdata: *mut c_void,
    instance: GDExtensionClassInstancePtr,
    args: *const GDExtensionConstVariantPtr,
    arg_count: GDExtensionInt,
    ret: GDExtensionVariantPtr,
    error: *mut GDExtensionCallError,
    total_arg_count: usize,
    default_variants: &[VariantBuffer],
) {
    let provided = if arg_count <= 0 { 0 } else { arg_count as usize };
    if default_variants.is_empty() || provided >= total_arg_count {
        call_func(orig_userdata, instance, args, arg_count, ret, error);
        return;
    }
    let min_args = total_arg_count.saturating_sub(default_variants.len());
    if provided < min_args || (provided > 0 && args.is_null()) {
        call_func(orig_userdata, instance, args, arg_count, ret, error);
        return;
    }
    let mut stack_buf: [GDExtensionConstVariantPtr; 16] = [std::ptr::null(); 16];
    let mut heap_buf: Vec<GDExtensionConstVariantPtr>;
    let full_args: &mut [GDExtensionConstVariantPtr] = if total_arg_count <= stack_buf.len() {
        &mut stack_buf[..total_arg_count]
    } else {
        heap_buf = vec![std::ptr::null(); total_arg_count];
        &mut heap_buf[..total_arg_count]
    };
    for i in 0..provided {
        full_args[i] = *args.add(i);
    }
    for i in provided..total_arg_count {
        full_args[i] = default_variants[i - min_args].data.as_ptr() as GDExtensionConstVariantPtr;
    }
    call_func(
        orig_userdata,
        instance,
        full_args.as_ptr(),
        total_arg_count as GDExtensionInt,
        ret,
        error,
    );
}

unsafe extern "C" fn default_args_call_bridge(
    method_userdata: *mut c_void,
    instance: GDExtensionClassInstancePtr,
    args: *const GDExtensionConstVariantPtr,
    arg_count: GDExtensionInt,
    ret: GDExtensionVariantPtr,
    error: *mut GDExtensionCallError,
) {
    if method_userdata.is_null() {
        return;
    }
    let bridge = &*(method_userdata as *const DefaultArgsBridgeData);
    invoke_call_with_defaults(
        bridge.call_func,
        std::ptr::null_mut(),
        instance,
        args,
        arg_count,
        ret,
        error,
        bridge.total_arg_count,
        &bridge.default_variants,
    );
}

unsafe extern "C" fn generic_call_bridge(
    method_userdata: *mut c_void,
    instance: GDExtensionClassInstancePtr,
    args: *const GDExtensionConstVariantPtr,
    arg_count: GDExtensionInt,
    ret: GDExtensionVariantPtr,
    error: *mut GDExtensionCallError,
) {
    if method_userdata.is_null() {
        return;
    }
    let bridge = &*(method_userdata as *const PtrcallBridgeData);
    invoke_call_with_defaults(
        bridge.call_func,
        bridge.orig_userdata,
        instance,
        args,
        arg_count,
        ret,
        error,
        bridge.arg_types.len(),
        &bridge.default_variants,
    );
}

unsafe extern "C" fn generic_ptrcall_bridge(
    method_userdata: *mut c_void,
    instance: GDExtensionClassInstancePtr,
    args: *const *const c_void,
    ret: *mut c_void,
) {
    if method_userdata.is_null() {
        return;
    }
    let bridge = &*(method_userdata as *const PtrcallBridgeData);

    let arg_count = bridge.arg_types.len();
    let mut var_bufs: Vec<VariantBuffer> = Vec::with_capacity(arg_count);
    for i in 0..arg_count {
        let mut vb = VariantBuffer::zeroed();
        if !args.is_null() {
            let arg_ptr = *args.add(i);
            if !arg_ptr.is_null() {
                let atype = bridge.arg_types[i];
                if atype == GDEXTENSION_VARIANT_TYPE_NIL {
                    variant_copy(vb.data.as_mut_ptr() as *mut c_void, arg_ptr);
                } else if let Some(ctor) = get_cached_from_type_ctor(atype) {
                    ctor(vb.data.as_mut_ptr() as *mut c_void, arg_ptr);
                } else {
                    variant_new_nil(vb.data.as_mut_ptr() as *mut c_void);
                }
            }
        }
        var_bufs.push(vb);
    }

    let arg_ptrs: Vec<GDExtensionConstVariantPtr> = var_bufs
        .iter()
        .map(|vb| vb.data.as_ptr() as GDExtensionConstVariantPtr)
        .collect();

    let mut ret_vb = VariantBuffer::zeroed();
    variant_new_nil(ret_vb.data.as_mut_ptr() as *mut c_void);
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };

    (bridge.call_func)(
        bridge.orig_userdata,
        instance,
        if arg_ptrs.is_empty() { std::ptr::null() } else { arg_ptrs.as_ptr() },
        arg_count as GDExtensionInt,
        ret_vb.data.as_mut_ptr() as GDExtensionVariantPtr,
        &mut err,
    );

    if bridge.has_return && !ret.is_null() {
        if bridge.return_type == GDEXTENSION_VARIANT_TYPE_NIL {
            variant_destroy(ret);
            variant_copy(ret, ret_vb.data.as_ptr() as GDExtensionConstVariantPtr);
        } else if let Some(ctor) = get_cached_to_type_ctor(bridge.return_type) {
            destroy_type_ptr(bridge.return_type, ret);
            ctor(ret, ret_vb.data.as_mut_ptr() as *mut c_void);
        }
    }
}

pub unsafe fn register_method_full_with_userdata_and_defaults(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    method_name: &'static str,
    call_func: GDExtensionClassMethodCall,
    ptrcall_func: Option<GDExtensionClassMethodPtrCall>,
    method_userdata: *mut c_void,
    method_flags: u32,
    has_return: bool,
    return_type: u32,
    return_class: Option<&'static str>,
    args: &'static [(u32, &'static str)],
    default_args: &[GDExtensionVariantPtr],
) {
    let reg_method_ptr = CLASSDB_REGISTER_METHOD.load(Ordering::Relaxed);
    if reg_method_ptr.is_null() {
        return;
    }
    let reg_method_fn: FnClassdbRegisterExtensionClassMethod = std::mem::transmute(reg_method_ptr);

    let method_name_sn = Box::leak(Box::new(ManagedStringName::new(method_name)));

    let mut return_info_ptr: *mut GDExtensionPropertyInfo = std::ptr::null_mut();
    if has_return {
        let ret_name_sn = Box::leak(Box::new(ManagedStringName::new("")));
        let ret_class_sn = Box::leak(Box::new(ManagedStringName::new(return_class.unwrap_or(""))));
        let rinfo = Box::leak(Box::new(GDExtensionPropertyInfo {
            r#type: return_type,
            name: ret_name_sn.as_ptr() as *mut c_void,
            class_name: ret_class_sn.as_ptr() as *mut c_void,
            hint: 0,
            hint_string: get_empty_string_ptr() as *mut c_void,
            usage: 6,
        }));
        return_info_ptr = rinfo as *mut _;
    }

    let mut args_info_ptr: *mut GDExtensionPropertyInfo = std::ptr::null_mut();
    let mut args_meta_ptr: *mut u32 = std::ptr::null_mut();
    if !args.is_empty() {
        let mut a_info: Vec<GDExtensionPropertyInfo> = Vec::with_capacity(args.len());
        let mut a_meta: Vec<u32> = Vec::with_capacity(args.len());
        for &(a_type, a_name) in args {
            let aname_sn = Box::leak(Box::new(ManagedStringName::new(a_name)));
            a_info.push(GDExtensionPropertyInfo {
                r#type: a_type,
                name: aname_sn.as_ptr() as *mut c_void,
                class_name: get_empty_string_name_ptr() as *mut c_void,
                hint: 0,
                hint_string: get_empty_string_ptr() as *mut c_void,
                usage: 6,
            });
            a_meta.push(0);
        }
        args_info_ptr = Box::leak(a_info.into_boxed_slice()).as_mut_ptr();
        args_meta_ptr = Box::leak(a_meta.into_boxed_slice()).as_mut_ptr();
    }

    let effective_defaults = if default_args.len() > args.len() {
        &default_args[default_args.len() - args.len()..]
    } else {
        default_args
    };

    let (leaked_defaults, default_variants_opt): (*mut GDExtensionVariantPtr, Option<Box<[VariantBuffer]>>) =
        if effective_defaults.is_empty() {
            (std::ptr::null_mut(), None)
        } else {
            (
                Box::leak(effective_defaults.to_vec().into_boxed_slice()).as_mut_ptr(),
                Some(clone_default_variants(effective_defaults)),
            )
        };

    let (final_call, final_ptrcall, final_userdata) = if let Some(pc) = ptrcall_func {
        if let Some(default_variants) = default_variants_opt.filter(|_| method_userdata.is_null()) {
            let bridge = Box::leak(Box::new(DefaultArgsBridgeData {
                call_func,
                total_arg_count: args.len(),
                default_variants,
            }));
            (
                default_args_call_bridge as GDExtensionClassMethodCall,
                pc,
                bridge as *mut DefaultArgsBridgeData as *mut c_void,
            )
        } else {
            (call_func, pc, method_userdata)
        }
    } else {
        let arg_types: &'static [u32] = Box::leak(
            args.iter().map(|&(t, _)| t).collect::<Vec<u32>>().into_boxed_slice(),
        );
        let bridge = Box::leak(Box::new(PtrcallBridgeData {
            call_func,
            orig_userdata: method_userdata,
            arg_types,
            has_return,
            return_type,
            default_variants: default_variants_opt.unwrap_or_default(),
        }));
        (
            generic_call_bridge as GDExtensionClassMethodCall,
            generic_ptrcall_bridge as GDExtensionClassMethodPtrCall,
            bridge as *mut PtrcallBridgeData as *mut c_void,
        )
    };

    let minfo = Box::leak(Box::new(GDExtensionClassMethodInfo {
        name: method_name_sn.as_ptr() as *mut c_void,
        method_userdata: final_userdata,
        call_func: Some(final_call),
        ptrcall_func: Some(final_ptrcall),
        method_flags,
        has_return_value: if has_return { 1 } else { 0 },
        return_value_info: return_info_ptr,
        return_value_metadata: 0,
        argument_count: args.len() as u32,
        arguments_info: args_info_ptr,
        arguments_metadata: args_meta_ptr,
        default_argument_count: effective_defaults.len() as u32,
        default_arguments: leaked_defaults,
    }));

    reg_method_fn(
        library,
        &class_sn as *const _ as *const c_void,
        minfo as *const _,
    );
}

pub unsafe fn register_virtual_method(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    method_name: &'static str,
    has_return: bool,
    return_type: u32,
    return_class: Option<&'static str>,
    args: &'static [(u32, &'static str)],
) {
    let reg_vmethod_ptr = CLASSDB_REGISTER_VIRTUAL_METHOD.load(Ordering::Relaxed);
    if reg_vmethod_ptr.is_null() {
        return;
    }
    let reg_vmethod_fn: FnClassdbRegisterExtensionClassVirtualMethod = std::mem::transmute(reg_vmethod_ptr);

    let method_name_sn = Box::leak(Box::new(ManagedStringName::new(method_name)));

    let ret_name_sn = Box::leak(Box::new(ManagedStringName::new("")));
    let ret_class_sn = Box::leak(Box::new(ManagedStringName::new(return_class.unwrap_or(""))));
    let return_value = GDExtensionPropertyInfo {
        r#type: if has_return { return_type } else { GDEXTENSION_VARIANT_TYPE_NIL },
        name: ret_name_sn.as_ptr() as *mut c_void,
        class_name: ret_class_sn.as_ptr() as *mut c_void,
        hint: 0,
        hint_string: get_empty_string_ptr() as *mut c_void,
        usage: 6,
    };

    let mut args_info_ptr: *mut GDExtensionPropertyInfo = std::ptr::null_mut();
    let mut args_meta_ptr: *mut u32 = std::ptr::null_mut();
    if !args.is_empty() {
        let mut a_info: Vec<GDExtensionPropertyInfo> = Vec::with_capacity(args.len());
        let mut a_meta: Vec<u32> = Vec::with_capacity(args.len());
        for &(a_type, a_name) in args {
            let aname_sn = Box::leak(Box::new(ManagedStringName::new(a_name)));
            a_info.push(GDExtensionPropertyInfo {
                r#type: a_type,
                name: aname_sn.as_ptr() as *mut c_void,
                class_name: get_empty_string_name_ptr() as *mut c_void,
                hint: 0,
                hint_string: get_empty_string_ptr() as *mut c_void,
                usage: 6,
            });
            a_meta.push(0);
        }
        args_info_ptr = Box::leak(a_info.into_boxed_slice()).as_mut_ptr();
        args_meta_ptr = Box::leak(a_meta.into_boxed_slice()).as_mut_ptr();
    }

    let minfo = Box::leak(Box::new(GDExtensionClassVirtualMethodInfo {
        name: method_name_sn.as_ptr() as *mut c_void,
        method_flags: GDEXTENSION_METHOD_FLAG_VIRTUAL,
        return_value,
        return_value_metadata: 0,
        argument_count: args.len() as u32,
        arguments: args_info_ptr,
        arguments_metadata: args_meta_ptr,
    }));

    reg_vmethod_fn(
        library,
        &class_sn as *const usize as *const c_void,
        minfo as *const _,
    );
}

pub unsafe fn register_method_full_with_userdata(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    method_name: &'static str,
    call_func: GDExtensionClassMethodCall,
    ptrcall_func: Option<GDExtensionClassMethodPtrCall>,
    method_userdata: *mut c_void,
    method_flags: u32,
    has_return: bool,
    return_type: u32,
    return_class: Option<&'static str>,
    args: &'static [(u32, &'static str)],
) {
    register_method_full_with_userdata_and_defaults(
        library, class_sn, method_name, call_func, ptrcall_func, method_userdata,
        method_flags, has_return, return_type, return_class, args, &[],
    );
}

pub unsafe fn register_method_defaults(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    method_name: &'static str,
    call_func: GDExtensionClassMethodCall,
    method_flags: u32,
    has_return: bool,
    return_type: u32,
    return_class: Option<&'static str>,
    args: &'static [(u32, &'static str)],
    default_args: &[GDExtensionVariantPtr],
) {
    register_method_full_with_userdata_and_defaults(
        library, class_sn, method_name, call_func, None, std::ptr::null_mut(),
        method_flags, has_return, return_type, return_class, args, default_args,
    );
}

pub unsafe fn register_method_defaults_ptrcall(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    method_name: &'static str,
    call_func: GDExtensionClassMethodCall,
    ptrcall_func: GDExtensionClassMethodPtrCall,
    method_flags: u32,
    has_return: bool,
    return_type: u32,
    return_class: Option<&'static str>,
    args: &'static [(u32, &'static str)],
    default_args: &[GDExtensionVariantPtr],
) {
    register_method_full_with_userdata_and_defaults(
        library, class_sn, method_name, call_func, Some(ptrcall_func), std::ptr::null_mut(),
        method_flags, has_return, return_type, return_class, args, default_args,
    );
}

pub unsafe fn register_method_with_ptrcall(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    method_name: &'static str,
    call_func: GDExtensionClassMethodCall,
    ptrcall_func: GDExtensionClassMethodPtrCall,
    method_flags: u32,
    has_return: bool,
    return_type: u32,
    return_class: Option<&'static str>,
    args: &'static [(u32, &'static str)],
) {
    register_method_full_with_userdata(
        library, class_sn, method_name, call_func, Some(ptrcall_func), std::ptr::null_mut(),
        method_flags, has_return, return_type, return_class, args,
    );
}

pub unsafe fn register_method_full(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    method_name: &'static str,
    call_func: GDExtensionClassMethodCall,
    ptrcall_func: Option<GDExtensionClassMethodPtrCall>,
    method_flags: u32,
    has_return: bool,
    return_type: u32,
    return_class: Option<&'static str>,
    args: &'static [(u32, &'static str)],
) {
    register_method_full_with_userdata(
        library, class_sn, method_name, call_func, ptrcall_func, std::ptr::null_mut(),
        method_flags, has_return, return_type, return_class, args,
    );
}

pub unsafe fn register_property_with_accessors_full(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    prop_type: u32,
    prop_name: &'static str,
    setter: &'static str,
    getter: &'static str,
    hint: u32,
    hint_string: &'static str,
    usage: u32,
) {
    let reg_prop_ptr = CLASSDB_REGISTER_PROPERTY.load(Ordering::Relaxed);
    if reg_prop_ptr.is_null() {
        return;
    }
    let reg_prop_fn: FnClassdbRegisterExtensionClassProperty = std::mem::transmute(reg_prop_ptr);

    let prop_name_sn = Box::leak(Box::new(ManagedStringName::new(prop_name)));
    let setter_sn = Box::leak(Box::new(ManagedStringName::new(setter)));
    let getter_sn = Box::leak(Box::new(ManagedStringName::new(getter)));
    let hint_str = Box::leak(Box::new(ManagedString::new(hint_string)));

    let pinfo = Box::leak(Box::new(GDExtensionPropertyInfo {
        r#type: prop_type,
        name: prop_name_sn.as_ptr() as *mut c_void,
        class_name: get_empty_string_name_ptr() as *mut c_void,
        hint,
        hint_string: hint_str.as_ptr() as *mut c_void,
        usage,
    }));

    reg_prop_fn(
        library,
        &class_sn as *const _ as *const c_void,
        pinfo as *const _,
        if setter.is_empty() { &EMPTY_STRING_NAME as *const _ as *const c_void } else { setter_sn.as_ptr() as *const c_void },
        if getter.is_empty() { &EMPTY_STRING_NAME as *const _ as *const c_void } else { getter_sn.as_ptr() as *const c_void },
    );
}

pub unsafe fn register_property_with_accessors(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    prop_type: u32,
    prop_name: &'static str,
    setter: &'static str,
    getter: &'static str,
) {
    register_property_with_accessors_full(library, class_sn, prop_type, prop_name, setter, getter, 0, "", 6);
}

pub unsafe fn bind_property_full(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    prop_type: u32,
    prop_name: &'static str,
    setter_override: Option<&'static str>,
    getter_override: Option<&'static str>,
    hint: u32,
    hint_string: &'static str,
    usage: u32,
    default_int: i64,
    default_float: f64,
) {
    let setter_name: &'static str = setter_override.unwrap_or_else(|| {
        Box::leak(format!("set_{}", prop_name).into_boxed_str())
    });
    let getter_name: &'static str = getter_override.unwrap_or_else(|| {
        Box::leak(format!("get_{}", prop_name).into_boxed_str())
    });

    let prop_name_sn = ManagedStringName::new(prop_name).into_raw();
    let prop_info = Box::leak(Box::new(BoundPropInfo {
        name: prop_name,
        name_sn: prop_name_sn,
        prop_type,
        setter_name,
        getter_name,
        default_int,
        default_float,
    }));

    let normal_flags = GDEXTENSION_METHOD_FLAG_NORMAL;
    let setter_args: &'static [(u32, &'static str)] = Box::leak(vec![(prop_type, "value")].into_boxed_slice());

    // 1. Setter method: set_<prop_name>(value)
    register_method_full_with_userdata(
        library,
        class_sn,
        setter_name,
        generic_prop_set_call,
        Some(generic_prop_set_ptrcall),
        prop_info as *mut _ as *mut c_void,
        normal_flags,
        false,
        GDEXTENSION_VARIANT_TYPE_NIL,
        None,
        setter_args,
    );

    // 2. Getter method: get_<prop_name>() -> prop_type
    register_method_full_with_userdata(
        library,
        class_sn,
        getter_name,
        generic_prop_get_call,
        Some(generic_prop_get_ptrcall),
        prop_info as *mut _ as *mut c_void,
        normal_flags,
        true,
        prop_type,
        None,
        &[],
    );

    // Also register is_<prop_name> if bool, or vice-versa
    if prop_type == GDEXTENSION_VARIANT_TYPE_BOOL {
        let alt_getter = if getter_name.starts_with("get_") {
            Box::leak(format!("is_{}", prop_name).into_boxed_str()) as &'static str
        } else {
            Box::leak(format!("get_{}", prop_name).into_boxed_str()) as &'static str
        };
        register_method_full_with_userdata(
            library,
            class_sn,
            alt_getter,
            generic_prop_get_call,
            Some(generic_prop_get_ptrcall),
            prop_info as *mut _ as *mut c_void,
            normal_flags,
            true,
            prop_type,
            None,
            &[],
        );
    }

    // 3. Register property with accessors in ClassDB
    register_property_with_accessors_full(
        library,
        class_sn,
        prop_type,
        prop_name,
        setter_name,
        getter_name,
        hint,
        hint_string,
        usage,
    );
}

#[inline]
pub unsafe fn bind_prop(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    prop_type: u32,
    prop_name: &'static str,
) {
    bind_property_full(library, class_sn, prop_type, prop_name, None, None, 0, "", 6, 0, 0.0);
}

#[inline]
pub unsafe fn bind_prop_def(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    prop_type: u32,
    prop_name: &'static str,
    default_int: i64,
    default_float: f64,
) {
    bind_property_full(library, class_sn, prop_type, prop_name, None, None, 0, "", 6, default_int, default_float);
}

#[inline]
pub unsafe fn bind_prop_hint(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    prop_type: u32,
    prop_name: &'static str,
    hint: u32,
    hint_string: &'static str,
) {
    bind_property_full(library, class_sn, prop_type, prop_name, None, None, hint, hint_string, 6, 0, 0.0);
}

#[inline]
pub unsafe fn bind_prop_usage(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    prop_type: u32,
    prop_name: &'static str,
    hint: u32,
    hint_string: &'static str,
    usage: u32,
) {
    bind_property_full(library, class_sn, prop_type, prop_name, None, None, hint, hint_string, usage, 0, 0.0);
}

#[inline]
pub unsafe fn bind_prop_var(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    prop_type: u32,
    prop_name: &'static str,
) {
    bind_property_full(library, class_sn, prop_type, prop_name, None, None, 0, "", PROPERTY_USAGE_SCRIPT_VARIABLE, 0, 0.0);
}

pub unsafe fn bind_get_set(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    prop_type: u32,
    prop_name: &'static str,
) {
    let setter_name: &'static str = Box::leak(format!("set_{}", prop_name).into_boxed_str());
    let getter_name: &'static str = Box::leak(format!("get_{}", prop_name).into_boxed_str());
    let prop_name_sn = ManagedStringName::new(prop_name).into_raw();
    let prop_info = Box::leak(Box::new(BoundPropInfo {
        name: prop_name,
        name_sn: prop_name_sn,
        prop_type,
        setter_name,
        getter_name,
        default_int: 0,
        default_float: 0.0,
    }));
    let normal_flags = GDEXTENSION_METHOD_FLAG_NORMAL;
    let setter_args: &'static [(u32, &'static str)] = Box::leak(vec![(prop_type, "value")].into_boxed_slice());

    register_method_full_with_userdata(
        library,
        class_sn,
        setter_name,
        generic_prop_set_call,
        Some(generic_prop_set_ptrcall),
        prop_info as *mut _ as *mut c_void,
        normal_flags,
        false,
        GDEXTENSION_VARIANT_TYPE_NIL,
        None,
        setter_args,
    );

    register_method_full_with_userdata(
        library,
        class_sn,
        getter_name,
        generic_prop_get_call,
        Some(generic_prop_get_ptrcall),
        prop_info as *mut _ as *mut c_void,
        normal_flags,
        true,
        prop_type,
        None,
        &[],
    );
}

#[inline]
pub unsafe fn bind_prop_read_only(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    prop_type: u32,
    prop_name: &'static str,
) {
    bind_property_full(library, class_sn, prop_type, prop_name, None, None, 0, "", PROPERTY_USAGE_DEFAULT | PROPERTY_USAGE_READ_ONLY, 0, 0.0);
}

pub unsafe fn add_group(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    group_name: &'static str,
    prefix: &'static str,
) {
    let reg_group_ptr = CLASSDB_REGISTER_PROPERTY_GROUP.load(Ordering::Relaxed);
    if reg_group_ptr.is_null() {
        return;
    }
    let reg_group_fn: FnClassdbRegisterExtensionClassPropertyGroup = std::mem::transmute(reg_group_ptr);
    let g_name = ManagedString::new(group_name);
    let p_fix = ManagedString::new(prefix);
    reg_group_fn(
        library,
        &class_sn as *const _ as *const c_void,
        g_name.as_ptr(),
        p_fix.as_ptr(),
    );
}

pub unsafe fn add_subgroup(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    subgroup_name: &'static str,
    prefix: &'static str,
) {
    let reg_subgroup_ptr = CLASSDB_REGISTER_PROPERTY_SUBGROUP.load(Ordering::Relaxed);
    if reg_subgroup_ptr.is_null() {
        return;
    }
    let reg_subgroup_fn: FnClassdbRegisterExtensionClassPropertySubgroup = std::mem::transmute(reg_subgroup_ptr);
    let s_name = ManagedString::new(subgroup_name);
    let p_fix = ManagedString::new(prefix);
    reg_subgroup_fn(
        library,
        &class_sn as *const _ as *const c_void,
        s_name.as_ptr(),
        p_fix.as_ptr(),
    );
}

#[inline]
pub unsafe fn register_property(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    prop_type: u32,
    prop_name: &'static str,
) {
    bind_prop(library, class_sn, prop_type, prop_name);
}

pub unsafe fn register_signal(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    signal_name: &'static str,
    args: &'static [(u32, &'static str)],
) {
    let reg_sig_ptr = CLASSDB_REGISTER_SIGNAL.load(Ordering::Relaxed);
    if reg_sig_ptr.is_null() {
        return;
    }
    let reg_sig_fn: FnClassdbRegisterExtensionClassSignal = std::mem::transmute(reg_sig_ptr);

    let sig_name_sn = Box::leak(Box::new(ManagedStringName::new(signal_name)));
    let mut args_info: Vec<GDExtensionPropertyInfo> = Vec::with_capacity(args.len());
    for &(a_type, a_name) in args {
        let aname_sn = Box::leak(Box::new(ManagedStringName::new(a_name)));
        args_info.push(GDExtensionPropertyInfo {
            r#type: a_type,
            name: aname_sn.as_ptr() as *mut c_void,
            class_name: get_empty_string_name_ptr() as *mut c_void,
            hint: 0,
            hint_string: get_empty_string_ptr() as *mut c_void,
            usage: 6,
        });
    }
    let leaked_args = Box::leak(args_info.into_boxed_slice());

    reg_sig_fn(
        library,
        &class_sn as *const _ as *const c_void,
        sig_name_sn.as_ptr() as *const c_void,
        if args.is_empty() { std::ptr::null() } else { leaked_args.as_ptr() },
        args.len() as GDExtensionInt,
    );
}

pub unsafe fn register_integer_constant(
    library: GDExtensionClassLibraryPtr,
    class_sn: usize,
    enum_name: &'static str,
    const_name: &'static str,
    value: i64,
    is_bitfield: bool,
) {
    let reg_const_ptr = CLASSDB_REGISTER_INTEGER_CONSTANT.load(Ordering::Relaxed);
    if reg_const_ptr.is_null() {
        return;
    }
    let reg_const_fn: FnClassdbRegisterExtensionClassIntegerConstant = std::mem::transmute(reg_const_ptr);

    let enum_sn = Box::leak(Box::new(ManagedStringName::new(enum_name)));
    let const_sn = Box::leak(Box::new(ManagedStringName::new(const_name)));

    reg_const_fn(
        library,
        &class_sn as *const _ as *const c_void,
        enum_sn.as_ptr() as *const c_void,
        const_sn.as_ptr() as *const c_void,
        value,
        if is_bitfield { 1 } else { 0 },
    );
}

// ============================================================
// Generic Method Callbacks for ClassDB bindings
// ============================================================

pub unsafe extern "C" fn generic_void_call(
    _method_userdata: *mut c_void,
    _instance: GDExtensionClassInstancePtr,
    _args: *const GDExtensionConstVariantPtr,
    _arg_count: GDExtensionInt,
    _ret: GDExtensionVariantPtr,
    error: *mut GDExtensionCallError,
) {
    if !error.is_null() {
        (*error).error = GDEXTENSION_CALL_OK;
    }
}

pub unsafe extern "C" fn generic_bool_true_call(
    _method_userdata: *mut c_void,
    _instance: GDExtensionClassInstancePtr,
    _args: *const GDExtensionConstVariantPtr,
    _arg_count: GDExtensionInt,
    ret: GDExtensionVariantPtr,
    error: *mut GDExtensionCallError,
) {
    if !error.is_null() {
        (*error).error = GDEXTENSION_CALL_OK;
    }
    if !ret.is_null() {
        variant_from_bool(ret, true);
    }
}

pub unsafe extern "C" fn generic_bool_false_call(
    _method_userdata: *mut c_void,
    _instance: GDExtensionClassInstancePtr,
    _args: *const GDExtensionConstVariantPtr,
    _arg_count: GDExtensionInt,
    ret: GDExtensionVariantPtr,
    error: *mut GDExtensionCallError,
) {
    if !error.is_null() {
        (*error).error = GDEXTENSION_CALL_OK;
    }
    if !ret.is_null() {
        variant_from_bool(ret, false);
    }
}

pub unsafe extern "C" fn generic_nil_call(
    _method_userdata: *mut c_void,
    _instance: GDExtensionClassInstancePtr,
    _args: *const GDExtensionConstVariantPtr,
    _arg_count: GDExtensionInt,
    ret: GDExtensionVariantPtr,
    error: *mut GDExtensionCallError,
) {
    if !error.is_null() {
        (*error).error = GDEXTENSION_CALL_OK;
    }
    if !ret.is_null() {
        variant_new_nil(ret);
    }
}

pub unsafe extern "C" fn generic_array_call(
    _method_userdata: *mut c_void,
    _instance: GDExtensionClassInstancePtr,
    _args: *const GDExtensionConstVariantPtr,
    _arg_count: GDExtensionInt,
    ret: GDExtensionVariantPtr,
    error: *mut GDExtensionCallError,
) {
    if !error.is_null() {
        (*error).error = GDEXTENSION_CALL_OK;
    }
    if !ret.is_null() {
        variant_from_array(ret);
    }
}

pub unsafe extern "C" fn generic_int_zero_call(
    _method_userdata: *mut c_void,
    _instance: GDExtensionClassInstancePtr,
    _args: *const GDExtensionConstVariantPtr,
    _arg_count: GDExtensionInt,
    ret: GDExtensionVariantPtr,
    error: *mut GDExtensionCallError,
) {
    if !error.is_null() {
        (*error).error = GDEXTENSION_CALL_OK;
    }
    if !ret.is_null() {
        variant_from_int(ret, 0);
    }
}

pub unsafe extern "C" fn generic_prop_set_call(
    method_userdata: *mut c_void,
    instance: GDExtensionClassInstancePtr,
    args: *const GDExtensionConstVariantPtr,
    arg_count: GDExtensionInt,
    _ret: GDExtensionVariantPtr,
    error: *mut GDExtensionCallError,
) {
    if !error.is_null() {
        (*error).error = GDEXTENSION_CALL_OK;
    }
    if instance.is_null() || args.is_null() || arg_count < 1 || method_userdata.is_null() {
        return;
    }
    let prop_info = &*(method_userdata as *const BoundPropInfo);
    let rust_inst = &*(instance as *const RustNodeInstance);
    let val_var = *args.add(0);

    let copy_ptr = VARIANT_NEW_COPY.load(Ordering::Relaxed);
    if !copy_ptr.is_null() {
        let copy_fn: FnVariantNewCopy = std::mem::transmute(copy_ptr);
        let mut vb = VariantBuffer { data: [0u8; 48] };
        copy_fn(vb.data.as_mut_ptr() as *mut c_void, val_var);
        if let Ok(mut props) = rust_inst.properties.lock() {
            props.insert(prop_info.name_sn, vb);
        }
    }

    dispatch_class_property_set(rust_inst, prop_info.name_sn, val_var);

    if HAS_PROPERTY_SET_HOOKS.load(Ordering::Relaxed) {
        for hook in load_snapshot_slice(&PROPERTY_SET_HOOKS_PTR, &PROPERTY_SET_HOOKS_LEN) {
            hook(rust_inst, prop_info.name_sn, val_var);
        }
    }
}

pub unsafe extern "C" fn generic_prop_get_call(
    method_userdata: *mut c_void,
    instance: GDExtensionClassInstancePtr,
    _args: *const GDExtensionConstVariantPtr,
    _arg_count: GDExtensionInt,
    ret: GDExtensionVariantPtr,
    error: *mut GDExtensionCallError,
) {
    if !error.is_null() {
        (*error).error = GDEXTENSION_CALL_OK;
    }
    if ret.is_null() {
        return;
    }
    if instance.is_null() || method_userdata.is_null() {
        variant_new_nil(ret);
        return;
    }
    let prop_info = &*(method_userdata as *const BoundPropInfo);
    let rust_inst = &*(instance as *const RustNodeInstance);
    let copy_ptr = VARIANT_NEW_COPY.load(Ordering::Relaxed);

    if let Ok(props) = rust_inst.properties.lock() {
        if let Some(vb) = props.get(&prop_info.name_sn) {
            if !copy_ptr.is_null() {
                let copy_fn: FnVariantNewCopy = std::mem::transmute(copy_ptr);
                copy_fn(ret, vb.data.as_ptr() as *const c_void);
                return;
            }
        }
    }

    if prop_info.default_int != 0 && prop_info.prop_type == GDEXTENSION_VARIANT_TYPE_INT {
        variant_from_int(ret, prop_info.default_int);
        return;
    }
    if prop_info.default_float != 0.0 && prop_info.prop_type == GDEXTENSION_VARIANT_TYPE_FLOAT {
        variant_from_float(ret, prop_info.default_float);
        return;
    }

    construct_default_variant(ret, prop_info.prop_type);
}

pub unsafe extern "C" fn generic_prop_set_ptrcall(
    method_userdata: *mut c_void,
    instance: GDExtensionClassInstancePtr,
    args: *const *const c_void,
    _ret: *mut c_void,
) {
    if instance.is_null() || args.is_null() || method_userdata.is_null() {
        return;
    }
    let prop_info = &*(method_userdata as *const BoundPropInfo);
    let rust_inst = &*(instance as *const RustNodeInstance);
    let arg_ptr = *args.add(0);
    if arg_ptr.is_null() {
        return;
    }

    let mut vb = VariantBuffer::zeroed();
    if let Some(ctor) = get_cached_from_type_ctor(prop_info.prop_type) {
        ctor(vb.as_mut_ptr(), arg_ptr as *const c_void);
    } else {
        variant_new_nil(vb.as_mut_ptr());
    }

    // Store in `properties` BEFORE invoking callbacks so `on_property_set` / hooks
    // observe the updated value consistently in both dynamic call and ptrcall paths.
    let copy_ptr = VARIANT_NEW_COPY.load(Ordering::Relaxed);
    let stored_before = if !copy_ptr.is_null() {
        let copy_fn: FnVariantNewCopy = std::mem::transmute(copy_ptr);
        let mut stored = VariantBuffer::zeroed();
        copy_fn(stored.as_mut_ptr(), vb.as_ptr());
        if let Ok(mut props) = rust_inst.properties.lock() {
            props.insert(prop_info.name_sn, stored);
        }
        true
    } else {
        false
    };

    dispatch_class_property_set(rust_inst, prop_info.name_sn, vb.as_ptr());

    if HAS_PROPERTY_SET_HOOKS.load(Ordering::Relaxed) {
        for hook in load_snapshot_slice(&PROPERTY_SET_HOOKS_PTR, &PROPERTY_SET_HOOKS_LEN) {
            hook(rust_inst, prop_info.name_sn, vb.as_ptr());
        }
    }

    if !stored_before {
        if let Ok(mut props) = rust_inst.properties.lock() {
            props.insert(prop_info.name_sn, vb);
        }
    }
}

pub unsafe extern "C" fn generic_prop_get_ptrcall(
    method_userdata: *mut c_void,
    instance: GDExtensionClassInstancePtr,
    _args: *const *const c_void,
    ret: *mut c_void,
) {
    if ret.is_null() || instance.is_null() || method_userdata.is_null() {
        return;
    }
    let prop_info = &*(method_userdata as *const BoundPropInfo);
    let rust_inst = &*(instance as *const RustNodeInstance);

    if let Ok(props) = rust_inst.properties.lock() {
        if let Some(vb) = props.get(&prop_info.name_sn) {
            let vb_ptr = vb.data.as_ptr() as *const c_void;
            if let Some(ctor) = get_cached_to_type_ctor(prop_info.prop_type) {
                destroy_type_ptr(prop_info.prop_type, ret);
                ctor(ret, vb_ptr as *mut c_void);
                return;
            }
        }
    }

    match prop_info.prop_type {
        GDEXTENSION_VARIANT_TYPE_BOOL => {
            *(ret as *mut u8) = 0;
        }
        GDEXTENSION_VARIANT_TYPE_INT => {
            *(ret as *mut i64) = prop_info.default_int;
        }
        GDEXTENSION_VARIANT_TYPE_FLOAT => {
            *(ret as *mut f64) = prop_info.default_float;
        }
        _ => {
            let mut def_vb = VariantBuffer { data: [0u8; 48] };
            construct_default_variant(def_vb.data.as_mut_ptr() as *mut c_void, prop_info.prop_type);
            if let Some(ctor) = get_cached_to_type_ctor(prop_info.prop_type) {
                destroy_type_ptr(prop_info.prop_type, ret);
                ctor(ret, def_vb.data.as_ptr() as *mut c_void);
            }
        }
    }
}

// ============================================================
// Generic and Specific PtrCall Implementations (GDScript Validated Calls)
// ============================================================

pub unsafe extern "C" fn generic_ptrcall_void(
    _method_userdata: *mut c_void,
    _instance: GDExtensionClassInstancePtr,
    _args: *const *const c_void,
    _ret: *mut c_void,
) {}

pub unsafe extern "C" fn generic_ptrcall_bool_false(
    _method_userdata: *mut c_void,
    _instance: GDExtensionClassInstancePtr,
    _args: *const *const c_void,
    ret: *mut c_void,
) {
    if !ret.is_null() {
        *(ret as *mut u8) = 0;
    }
}

pub unsafe extern "C" fn generic_ptrcall_bool_true(
    _method_userdata: *mut c_void,
    _instance: GDExtensionClassInstancePtr,
    _args: *const *const c_void,
    ret: *mut c_void,
) {
    if !ret.is_null() {
        *(ret as *mut u8) = 1;
    }
}

pub unsafe extern "C" fn generic_ptrcall_int_zero(
    _method_userdata: *mut c_void,
    _instance: GDExtensionClassInstancePtr,
    _args: *const *const c_void,
    ret: *mut c_void,
) {
    if !ret.is_null() {
        *(ret as *mut i64) = 0;
    }
}

pub unsafe extern "C" fn generic_ptrcall_object_null(
    _method_userdata: *mut c_void,
    _instance: GDExtensionClassInstancePtr,
    _args: *const *const c_void,
    ret: *mut c_void,
) {
    if !ret.is_null() {
        *(ret as *mut *mut c_void) = std::ptr::null_mut();
    }
}

pub unsafe extern "C" fn generic_ptrcall_vector3_zero(
    _method_userdata: *mut c_void,
    _instance: GDExtensionClassInstancePtr,
    _args: *const *const c_void,
    ret: *mut c_void,
) {
    if !ret.is_null() {
        *(ret as *mut [f32; 3]) = [0.0, 0.0, 0.0];
    }
}

pub unsafe extern "C" fn generic_ptrcall_transform3d_identity(
    _method_userdata: *mut c_void,
    _instance: GDExtensionClassInstancePtr,
    _args: *const *const c_void,
    ret: *mut c_void,
) {
    if !ret.is_null() {
        *(ret as *mut [f32; 12]) = [
            1.0, 0.0, 0.0,
            0.0, 1.0, 0.0,
            0.0, 0.0, 1.0,
            0.0, 0.0, 0.0,
        ];
    }
}



pub unsafe fn node_set_process(obj: GDExtensionObjectPtr, enable: bool) {
    let mb = METHOD_SET_PROCESS.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let arg: u8 = if enable { 1 } else { 0 };
        let args = [&arg as *const u8 as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
    }
}

pub unsafe fn node_set_physics_process(obj: GDExtensionObjectPtr, enable: bool) {
    let mb = METHOD_SET_PHYSICS_PROCESS.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let arg: u8 = if enable { 1 } else { 0 };
        let args = [&arg as *const u8 as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
    }
}

pub unsafe fn node_get_process_delta_time(obj: GDExtensionObjectPtr) -> f64 {
    let mb = METHOD_GET_PROCESS_DELTA.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut delta: f64 = 0.0;
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), &mut delta as *mut f64 as *mut c_void);
        delta
    } else {
        1.0 / 60.0
    }
}

pub unsafe fn node_get_physics_process_delta_time(obj: GDExtensionObjectPtr) -> f64 {
    let mb = METHOD_GET_PHYSICS_PROCESS_DELTA.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut delta: f64 = 0.0;
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), &mut delta as *mut f64 as *mut c_void);
        delta
    } else {
        1.0 / 60.0
    }
}

pub unsafe fn rigidbody_set_center_of_mass_mode(obj: GDExtensionObjectPtr, mode: i64) {
    let mb = METHOD_SET_CENTER_OF_MASS_MODE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [&mode as *const i64 as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    if obj.is_null() {
        return;
    }
    let mut var = VariantBuffer { data: [0u8; 48] };
    variant_from_int(var.data.as_mut_ptr() as *mut c_void, mode);
    let args = [var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_center_of_mass_mode", &args);
}

pub unsafe fn rigidbody_set_gravity_scale(obj: GDExtensionObjectPtr, scale: f64) {
    let mb = METHOD_SET_GRAVITY_SCALE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [&scale as *const f64 as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    if obj.is_null() {
        return;
    }
    let mut var = VariantBuffer { data: [0u8; 48] };
    variant_from_float(var.data.as_mut_ptr() as *mut c_void, scale);
    let args = [var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_gravity_scale", &args);
}

pub unsafe fn rigidbody_get_gravity_scale(obj: GDExtensionObjectPtr) -> f64 {
    let mb = METHOD_GET_GRAVITY_SCALE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret: f64 = 0.0;
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), &mut ret as *mut f64 as *mut c_void);
        return ret;
    }
    call_object_method_ret_float(obj, "get_gravity_scale")
}

pub unsafe fn call_object_method_ret_vector3(obj: GDExtensionObjectPtr, method_name: &str) -> [f32; 3] {
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() || obj.is_null() {
        return [0.0, 0.0, 0.0];
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    let mut obj_var = VariantBuffer { data: [0u8; 48] };
    variant_from_object(obj_var.data.as_mut_ptr() as *mut c_void, obj);

    let m_sn_ptr = get_cached_string_name(method_name);
    let mut ret_var = VariantBuffer { data: [0u8; 48] };
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };

    call_fn(
        obj_var.data.as_mut_ptr() as *mut c_void,
        m_sn_ptr as *const c_void,
        std::ptr::null(),
        0,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );

    variant_to_vector3(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn call_object_method_ret_float(obj: GDExtensionObjectPtr, method_name: &str) -> f64 {
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() || obj.is_null() {
        return 0.0;
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    let mut obj_var = VariantBuffer { data: [0u8; 48] };
    variant_from_object(obj_var.data.as_mut_ptr() as *mut c_void, obj);

    let m_sn_ptr = get_cached_string_name(method_name);
    let mut ret_var = VariantBuffer { data: [0u8; 48] };
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };

    call_fn(
        obj_var.data.as_mut_ptr() as *mut c_void,
        m_sn_ptr as *const c_void,
        std::ptr::null(),
        0,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );

    variant_to_float(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn rigidbody_set_freeze_enabled(obj: GDExtensionObjectPtr, freeze: bool) {
    let mb = METHOD_SET_FREEZE_ENABLED.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let b: u8 = if freeze { 1 } else { 0 };
        let args = [&b as *const _ as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    if obj.is_null() {
        return;
    }
    let mut var = VariantBuffer { data: [0u8; 48] };
    variant_from_bool(var.data.as_mut_ptr() as *mut c_void, freeze);
    let args = [var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_freeze_enabled", &args);
}

pub unsafe fn rigidbody_set_freeze_mode(obj: GDExtensionObjectPtr, mode: i64) {
    let mb = METHOD_SET_FREEZE_MODE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [&mode as *const _ as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    if obj.is_null() {
        return;
    }
    let mut var = VariantBuffer { data: [0u8; 48] };
    variant_from_int(var.data.as_mut_ptr() as *mut c_void, mode);
    let args = [var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_freeze_mode", &args);
}

pub unsafe fn rigidbody_set_linear_velocity(obj: GDExtensionObjectPtr, vel: [f32; 3]) {
    let mb = METHOD_SET_LINEAR_VELOCITY.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [&vel as *const _ as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    if obj.is_null() {
        return;
    }
    let mut vec_var = VariantBuffer { data: [0u8; 48] };
    variant_from_vector3(vec_var.data.as_mut_ptr() as *mut c_void, vel);
    let args = [vec_var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_linear_velocity", &args);
}

pub unsafe fn rigidbody_get_linear_velocity(obj: GDExtensionObjectPtr) -> [f32; 3] {
    let mb = METHOD_GET_LINEAR_VELOCITY.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret = [0.0f32; 3];
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), ret.as_mut_ptr() as *mut c_void);
        return ret;
    }
    call_object_method_ret_vector3(obj, "get_linear_velocity")
}

pub unsafe fn rigidbody_set_angular_velocity(obj: GDExtensionObjectPtr, vel: [f32; 3]) {
    let mb = METHOD_SET_ANGULAR_VELOCITY.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [&vel as *const _ as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    if obj.is_null() {
        return;
    }
    let mut vec_var = VariantBuffer { data: [0u8; 48] };
    variant_from_vector3(vec_var.data.as_mut_ptr() as *mut c_void, vel);
    let args = [vec_var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_angular_velocity", &args);
}

pub unsafe fn rigidbody_get_angular_velocity(obj: GDExtensionObjectPtr) -> [f32; 3] {
    let mb = METHOD_GET_ANGULAR_VELOCITY.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret = [0.0f32; 3];
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), ret.as_mut_ptr() as *mut c_void);
        return ret;
    }
    call_object_method_ret_vector3(obj, "get_angular_velocity")
}

pub unsafe fn rigidbody_set_use_custom_integrator(obj: GDExtensionObjectPtr, enable: bool) {
    let mb = METHOD_SET_USE_CUSTOM_INTEGRATOR.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let b: u8 = if enable { 1 } else { 0 };
        let args = [&b as *const _ as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    if obj.is_null() {
        return;
    }
    let mut var = VariantBuffer { data: [0u8; 48] };
    variant_from_bool(var.data.as_mut_ptr() as *mut c_void, enable);
    let args = [var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_use_custom_integrator", &args);
}

pub unsafe fn rigidbody_is_using_custom_integrator(obj: GDExtensionObjectPtr) -> bool {
    let mb = METHOD_IS_USING_CUSTOM_INTEGRATOR.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret: u8 = 0;
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), &mut ret as *mut _ as *mut c_void);
        return ret != 0;
    }
    call_object_method_ret_bool(obj, "is_using_custom_integrator")
}

pub unsafe fn rigidbody_is_lock_rotation_enabled(obj: GDExtensionObjectPtr) -> bool {
    let mb = METHOD_IS_LOCK_ROTATION_ENABLED.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret: u8 = 0;
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), &mut ret as *mut _ as *mut c_void);
        return ret != 0;
    }
    call_object_method_ret_bool(obj, "is_lock_rotation_enabled")
}

pub unsafe fn rigidbody_set_lock_rotation_enabled(obj: GDExtensionObjectPtr, enable: bool) {
    let mb = METHOD_SET_LOCK_ROTATION_ENABLED.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let b: u8 = if enable { 1 } else { 0 };
        let args = [&b as *const _ as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    if obj.is_null() {
        return;
    }
    let mut var = VariantBuffer { data: [0u8; 48] };
    variant_from_bool(var.data.as_mut_ptr() as *mut c_void, enable);
    let args = [var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_lock_rotation_enabled", &args);
}

pub unsafe fn rigidbody_set_max_contacts_reported(obj: GDExtensionObjectPtr, amount: i32) {
    let mb = METHOD_SET_MAX_CONTACTS_REPORTED.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let amount_i64 = amount as i64;
        let args = [&amount_i64 as *const i64 as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    if obj.is_null() {
        return;
    }
    let mut var = VariantBuffer { data: [0u8; 48] };
    variant_from_int(var.data.as_mut_ptr() as *mut c_void, amount as i64);
    let args = [var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_max_contacts_reported", &args);
}

pub unsafe fn rigidbody_set_contact_monitor(obj: GDExtensionObjectPtr, enable: bool) {
    let mb = METHOD_SET_CONTACT_MONITOR.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let b: u8 = if enable { 1 } else { 0 };
        let args = [&b as *const _ as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    if obj.is_null() {
        return;
    }
    let mut var = VariantBuffer { data: [0u8; 48] };
    variant_from_bool(var.data.as_mut_ptr() as *mut c_void, enable);
    let args = [var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_contact_monitor", &args);
}

pub unsafe fn rigidbody_set_mass(obj: GDExtensionObjectPtr, mass: f64) {
    let mb = METHOD_SET_MASS.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [&mass as *const f64 as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    if obj.is_null() {
        return;
    }
    let mut var = VariantBuffer { data: [0u8; 48] };
    variant_from_float(var.data.as_mut_ptr() as *mut c_void, mass);
    let args = [var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_mass", &args);
}

pub unsafe fn rigidbody_get_mass(obj: GDExtensionObjectPtr) -> f64 {
    let mb = METHOD_GET_MASS.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret: f64 = 0.0;
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), &mut ret as *mut f64 as *mut c_void);
        return ret;
    }
    call_object_method_ret_float(obj, "get_mass")
}

pub unsafe fn rigidbody_set_center_of_mass(obj: GDExtensionObjectPtr, com: &[f32; 3]) {
    let mb = METHOD_SET_CENTER_OF_MASS.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [com.as_ptr() as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    if obj.is_null() {
        return;
    }
    let mut var = VariantBuffer { data: [0u8; 48] };
    variant_from_vector3(var.data.as_mut_ptr() as *mut c_void, *com);
    let args = [var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_center_of_mass", &args);
}

pub unsafe fn rigidbody_get_center_of_mass(obj: GDExtensionObjectPtr) -> [f32; 3] {
    let mb = METHOD_GET_CENTER_OF_MASS.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret = [0.0f32; 3];
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), ret.as_mut_ptr() as *mut c_void);
        return ret;
    }
    call_object_method_ret_vector3(obj, "get_center_of_mass")
}

pub unsafe fn rigidbody_apply_central_impulse(obj: GDExtensionObjectPtr, impulse: &[f32; 3]) {
    let mb = METHOD_RIGIDBODY_APPLY_CENTRAL_IMPULSE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [impulse.as_ptr() as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    if obj.is_null() {
        return;
    }
    let mut var = VariantBuffer { data: [0u8; 48] };
    variant_from_vector3(var.data.as_mut_ptr() as *mut c_void, *impulse);
    let args = [var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "apply_central_impulse", &args);
}

pub unsafe fn rigidbody_apply_torque_impulse(obj: GDExtensionObjectPtr, impulse: &[f32; 3]) {
    let mb = METHOD_RIGIDBODY_APPLY_TORQUE_IMPULSE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [impulse.as_ptr() as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    if obj.is_null() {
        return;
    }
    let mut var = VariantBuffer { data: [0u8; 48] };
    variant_from_vector3(var.data.as_mut_ptr() as *mut c_void, *impulse);
    let args = [var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "apply_torque_impulse", &args);
}

pub unsafe fn node3d_get_global_transform(obj: GDExtensionObjectPtr) -> [f32; 12] {
    let mb = METHOD_NODE3D_GET_GLOBAL_TRANSFORM.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut trans = [
            1.0f32, 0.0, 0.0,
            0.0, 1.0, 0.0,
            0.0, 0.0, 1.0,
            0.0, 0.0, 0.0,
        ];
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), trans.as_mut_ptr() as *mut c_void);
        return trans;
    }
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if !call_ptr.is_null() && !obj.is_null() {
        let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
        let mut node_var = VariantBuffer { data: [0u8; 48] };
        variant_from_object(node_var.data.as_mut_ptr() as *mut c_void, obj);
        let m_sn_ptr = get_cached_string_name("get_global_transform");
        let mut ret_var = VariantBuffer { data: [0u8; 48] };
        let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };
        call_fn(
            node_var.data.as_mut_ptr() as *mut c_void,
            m_sn_ptr as *const c_void,
            std::ptr::null(),
            0,
            ret_var.data.as_mut_ptr() as *mut c_void,
            &mut err,
        );
        return variant_to_transform3d(ret_var.data.as_ptr() as *const c_void);
    }
    [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0]
}

pub unsafe fn variant_to_transform3d(var: GDExtensionConstVariantPtr) -> [f32; 12] {
    let mut trans = [
        1.0f32, 0.0, 0.0,
        0.0, 1.0, 0.0,
        0.0, 0.0, 1.0,
        0.0, 0.0, 0.0,
    ];
    if !var.is_null() {
        if let Some(ctor) = get_cached_to_type_ctor(GDEXTENSION_VARIANT_TYPE_TRANSFORM3D) {
            ctor(trans.as_mut_ptr() as *mut c_void, var as *mut c_void);
        }
    }
    trans
}

pub unsafe fn call_object_method_ret_obj(obj: GDExtensionObjectPtr, method_name: &str) -> GDExtensionObjectPtr {
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() || obj.is_null() {
        return std::ptr::null_mut();
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    let mut obj_var = VariantBuffer::zeroed();
    variant_from_object(obj_var.data.as_mut_ptr() as *mut c_void, obj);

    let m_sn_ptr = get_cached_string_name(method_name);
    let mut ret_var = VariantBuffer::zeroed();
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };

    call_fn(
        obj_var.data.as_mut_ptr() as *mut c_void,
        m_sn_ptr as *const c_void,
        std::ptr::null(),
        0,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );

    variant_to_object(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn call_object_method_ret_string(obj: GDExtensionObjectPtr, method_name: &str) -> String {
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() || obj.is_null() {
        return String::new();
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    let mut obj_var = VariantBuffer::zeroed();
    variant_from_object(obj_var.data.as_mut_ptr() as *mut c_void, obj);

    let m_sn_ptr = get_cached_string_name(method_name);
    let mut ret_var = VariantBuffer::zeroed();
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };

    call_fn(
        obj_var.data.as_mut_ptr() as *mut c_void,
        m_sn_ptr as *const c_void,
        std::ptr::null(),
        0,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );

    variant_to_rust_string(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn node_get_script_obj(obj: GDExtensionObjectPtr) -> GDExtensionObjectPtr {
    call_object_method_ret_obj(obj, "get_script")
}

pub unsafe fn node_get_name_string(obj: GDExtensionObjectPtr) -> String {
    call_object_method_ret_string(obj, "get_name")
}

pub unsafe fn global_get_singleton(name: &str) -> GDExtensionObjectPtr {
    if name == "Engine" {
        let cached = ENGINE_SINGLETON.load(Ordering::Relaxed);
        if !cached.is_null() {
            return cached;
        }
    }
    let fn_ptr = GLOBAL_GET_SINGLETON.load(Ordering::Relaxed);
    if fn_ptr.is_null() {
        return std::ptr::null_mut();
    }
    let f: FnGlobalGetSingleton = std::mem::transmute(fn_ptr);
    let sn_ptr = get_cached_string_name(name);
    f(sn_ptr as *const c_void)
}

#[inline(always)]
pub unsafe fn engine_is_editor_hint() -> bool {
    match CACHED_IS_EDITOR_HINT.load(Ordering::Relaxed) {
        1 => return false,
        2 => return true,
        _ => {}
    }
    let mut engine = ENGINE_SINGLETON.load(Ordering::Relaxed);
    if engine.is_null() {
        engine = global_get_singleton("Engine");
        if engine.is_null() {
            return false;
        }
        ENGINE_SINGLETON.store(engine, Ordering::Relaxed);
    }
    let mb = METHOD_ENGINE_IS_EDITOR_HINT.load(Ordering::Relaxed);
    let ptrcall_ptr = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    let is_editor = if !mb.is_null() && !ptrcall_ptr.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall_ptr);
        let mut ret: u8 = 0;
        ptrcall_fn(mb as *mut c_void, engine, std::ptr::null(), &mut ret as *mut u8 as *mut c_void);
        ret != 0
    } else {
        call_object_method_ret_bool(engine, "is_editor_hint")
    };
    CACHED_IS_EDITOR_HINT.store(if is_editor { 2 } else { 1 }, Ordering::Relaxed);
    is_editor
}

#[inline(always)]
pub unsafe fn engine_get_physics_frames() -> u64 {
    let mut engine = ENGINE_SINGLETON.load(Ordering::Relaxed);
    if engine.is_null() {
        engine = global_get_singleton("Engine");
        if engine.is_null() {
            return 0;
        }
        ENGINE_SINGLETON.store(engine, Ordering::Relaxed);
    }
    let mb = METHOD_ENGINE_GET_PHYSICS_FRAMES.load(Ordering::Relaxed);
    let ptrcall_ptr = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall_ptr.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall_ptr);
        let mut ret: i64 = 0;
        ptrcall_fn(mb as *mut c_void, engine, std::ptr::null(), &mut ret as *mut i64 as *mut c_void);
        return ret as u64;
    }
    call_object_method_ret_int(engine, "get_physics_frames") as u64
}

pub unsafe fn node_is_class(obj: GDExtensionObjectPtr, class_name: &str) -> bool {
    if obj.is_null() {
        return false;
    }
    if let Some(inst) = get_rust_instance(obj) {
        if is_rust_subclass_of((*inst).class_name, class_name) {
            return true;
        }
    }
    let mb = METHOD_OBJECT_IS_CLASS.load(Ordering::Relaxed);
    let ptrcall_ptr = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall_ptr.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall_ptr);
        let sn_ptr = get_cached_string_name(class_name);
        let args = [sn_ptr as *const c_void];
        let mut ret: u8 = 0;
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), &mut ret as *mut u8 as *mut c_void);
        return ret != 0;
    }
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() {
        return false;
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    let mut obj_var = VariantBuffer::zeroed();
    variant_from_object(obj_var.data.as_mut_ptr() as *mut c_void, obj);

    let mut name_var = VariantBuffer::zeroed();
    variant_from_string(name_var.data.as_mut_ptr() as *mut c_void, class_name);

    let args = [name_var.data.as_ptr() as GDExtensionConstVariantPtr];
    let m_sn_ptr = get_cached_string_name("is_class");
    let mut ret_var = VariantBuffer::zeroed();
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };

    call_fn(
        obj_var.data.as_mut_ptr() as *mut c_void,
        m_sn_ptr as *const c_void,
        args.as_ptr(),
        1,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );

    variant_to_bool(ret_var.data.as_ptr() as *const c_void)
}

#[inline]
pub unsafe fn node_is_inside_tree(obj: GDExtensionObjectPtr) -> bool {
    if obj.is_null() {
        return false;
    }
    let mb = METHOD_NODE_IS_INSIDE_TREE.load(Ordering::Relaxed);
    let ptrcall_ptr = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall_ptr.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall_ptr);
        let mut ret: u8 = 0;
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), &mut ret as *mut u8 as *mut c_void);
        return ret != 0;
    }
    call_object_method_ret_bool(obj, "is_inside_tree")
}

pub unsafe fn node_is_ancestor_of(ancestor: GDExtensionObjectPtr, descendant: GDExtensionObjectPtr) -> bool {
    if ancestor.is_null() || descendant.is_null() {
        return false;
    }
    let mut cur = node_get_parent(descendant);
    while !cur.is_null() {
        if cur == ancestor {
            return true;
        }
        cur = node_get_parent(cur);
    }
    false
}

#[inline]
pub unsafe fn node_get_owner(obj: GDExtensionObjectPtr) -> GDExtensionObjectPtr {
    if obj.is_null() {
        return std::ptr::null_mut();
    }
    let mb = METHOD_NODE_GET_OWNER.load(Ordering::Relaxed);
    let ptrcall_ptr = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall_ptr.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall_ptr);
        let mut ret: GDExtensionObjectPtr = std::ptr::null_mut();
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), &mut ret as *mut GDExtensionObjectPtr as *mut c_void);
        return ret;
    }
    call_object_method_ret_obj(obj, "get_owner")
}

pub unsafe fn node_set_owner(obj: GDExtensionObjectPtr, owner: GDExtensionObjectPtr) {
    if obj.is_null() || owner.is_null() {
        return;
    }
    let mb = METHOD_NODE_SET_OWNER.load(Ordering::Relaxed);
    let ptrcall_ptr = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall_ptr.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall_ptr);
        let args = [&owner as *const GDExtensionObjectPtr as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut o_var = VariantBuffer::zeroed();
    variant_from_object(o_var.data.as_mut_ptr() as *mut c_void, owner);
    let args = [o_var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_owner", &args);
}

pub unsafe fn node_move_child(parent: GDExtensionObjectPtr, child: GDExtensionObjectPtr, to_index: i32) {
    if parent.is_null() || child.is_null() {
        return;
    }
    let mb = METHOD_NODE_MOVE_CHILD.load(Ordering::Relaxed);
    let ptrcall_ptr = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall_ptr.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall_ptr);
        let idx_i64 = to_index as i64;
        let args = [
            &child as *const GDExtensionObjectPtr as *const c_void,
            &idx_i64 as *const i64 as *const c_void,
        ];
        ptrcall_fn(mb as *mut c_void, parent, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut c_var = VariantBuffer::zeroed();
    variant_from_object(c_var.data.as_mut_ptr() as *mut c_void, child);
    let mut idx_var = VariantBuffer::zeroed();
    variant_from_int(idx_var.data.as_mut_ptr() as *mut c_void, to_index as i64);
    let args = [
        c_var.data.as_ptr() as GDExtensionConstVariantPtr,
        idx_var.data.as_ptr() as GDExtensionConstVariantPtr,
    ];
    call_object_method_void(parent, "move_child", &args);
}

pub unsafe fn node_get_index(obj: GDExtensionObjectPtr) -> i32 {
    if obj.is_null() {
        return -1;
    }
    let mb = METHOD_NODE_GET_INDEX.load(Ordering::Relaxed);
    let ptrcall_ptr = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall_ptr.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall_ptr);
        let include_internal: u8 = 0;
        let args = [&include_internal as *const u8 as *const c_void];
        let mut ret: i64 = -1;
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), &mut ret as *mut i64 as *mut c_void);
        return ret as i32;
    }
    call_object_method_ret_int(obj, "get_index") as i32
}

pub unsafe fn node_set_process_mode(obj: GDExtensionObjectPtr, mode: i32) {
    if obj.is_null() {
        return;
    }
    let mb = METHOD_NODE_SET_PROCESS_MODE.load(Ordering::Relaxed);
    let ptrcall_ptr = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall_ptr.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall_ptr);
        let mode_i64 = mode as i64;
        let args = [&mode_i64 as *const i64 as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut m_var = VariantBuffer::zeroed();
    variant_from_int(m_var.data.as_mut_ptr() as *mut c_void, mode as i64);
    let args = [m_var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_process_mode", &args);
}

pub unsafe fn node_queue_free(obj: GDExtensionObjectPtr) {
    if obj.is_null() {
        return;
    }
    let mb = METHOD_NODE_QUEUE_FREE.load(Ordering::Relaxed);
    let ptrcall_ptr = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall_ptr.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall_ptr);
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), std::ptr::null_mut());
        return;
    }
    call_object_method_void(obj, "queue_free", &[]);
}

pub unsafe fn node_set_meta(obj: GDExtensionObjectPtr, key: &str, meta_obj: GDExtensionObjectPtr) {
    if obj.is_null() {
        return;
    }
    let mut k_var = VariantBuffer::zeroed();
    variant_from_string(k_var.data.as_mut_ptr() as *mut c_void, key);
    let mut v_var = VariantBuffer::zeroed();
    variant_from_object(v_var.data.as_mut_ptr() as *mut c_void, meta_obj);
    let args = [
        k_var.data.as_ptr() as GDExtensionConstVariantPtr,
        v_var.data.as_ptr() as GDExtensionConstVariantPtr,
    ];
    call_object_method_void(obj, "set_meta", &args);
}

pub unsafe fn call_deferred(obj: GDExtensionObjectPtr, method_name: &str) {
    if obj.is_null() {
        return;
    }
    let sn_ptr = get_cached_string_name(method_name);
    let mut m_var = VariantBuffer::zeroed();
    variant_from_string_name(m_var.data.as_mut_ptr() as *mut c_void, sn_ptr);
    let args = [m_var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "call_deferred", &args);
}

pub unsafe fn call_deferred_3(
    obj: GDExtensionObjectPtr,
    method_name: &str,
    a1: GDExtensionConstVariantPtr,
    a2: GDExtensionConstVariantPtr,
    a3: GDExtensionConstVariantPtr,
) {
    if obj.is_null() {
        return;
    }
    let mut m_var = VariantBuffer::zeroed();
    variant_from_string(m_var.data.as_mut_ptr() as *mut c_void, method_name);
    let args = [
        m_var.data.as_ptr() as GDExtensionConstVariantPtr,
        a1,
        a2,
        a3,
    ];
    call_object_method_void(obj, "call_deferred", &args);
}


pub unsafe fn call_script_method(
    obj: GDExtensionObjectPtr,
    method_name: &str,
    args: &[GDExtensionConstVariantPtr],
) -> bool {
    let has_method_ptr = OBJECT_HAS_SCRIPT_METHOD.load(Ordering::Relaxed);
    let call_method_ptr = OBJECT_CALL_SCRIPT_METHOD.load(Ordering::Relaxed);
    if has_method_ptr.is_null() || call_method_ptr.is_null() || obj.is_null() {
        return false;
    }
    let has_method_fn: FnObjectHasScriptMethod = std::mem::transmute(has_method_ptr);
    let call_method_fn: FnObjectCallScriptMethod = std::mem::transmute(call_method_ptr);

    let m_sn_ptr = get_cached_string_name(method_name);
    if has_method_fn(obj, m_sn_ptr) == 0 {
        return false;
    }

    let mut ret_var = VariantBuffer::zeroed();
    let mut call_err = GDExtensionCallError {
        error: 0,
        argument: 0,
        expected: 0,
    };

    call_method_fn(
        obj,
        m_sn_ptr,
        if args.is_empty() { std::ptr::null() } else { args.as_ptr() },
        args.len() as i64,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut call_err,
    );

    true
}

pub unsafe fn call_virtual_method_0(
    obj: GDExtensionObjectPtr,
    method_name: &str,
) -> bool {
    call_script_method(obj, method_name, &[])
}

pub unsafe fn call_virtual_method_1_float(
    obj: GDExtensionObjectPtr,
    method_name: &str,
    val: f64,
) -> bool {
    let mut float_var = VariantBuffer::zeroed();
    variant_from_float(float_var.data.as_mut_ptr() as *mut c_void, val);
    let arg_ptr = float_var.data.as_ptr() as GDExtensionConstVariantPtr;
    let args = [arg_ptr];
    call_script_method(obj, method_name, &args)
}


pub unsafe extern "C" fn rust_class_notification(
    instance: GDExtensionClassInstancePtr,
    what: i32,
    reversed: GDExtensionBool,
) {
    if instance.is_null() {
        return;
    }
    let rust_inst = &*(instance as *const RustNodeInstance);
    if rust_inst.godot_object.is_null() {
        return;
    }

    if !rust_inst.class_desc.is_null() {
        let desc = &*rust_inst.class_desc;
        let chain = if reversed != 0 {
            desc.notif_rev
        } else {
            desc.notif_fwd
        };
        for &handler in chain {
            handler(rust_inst, what);
        }
    }

    if HAS_NOTIFICATION_HOOKS.load(Ordering::Relaxed) {
        for &hook in load_snapshot_slice(&NOTIFICATION_HOOKS_PTR, &NOTIFICATION_HOOKS_LEN) {
            hook(rust_inst, what);
        }
    }
}


pub unsafe fn variant_destroy(var: GDExtensionVariantPtr) {
    if !var.is_null() {
        let vtype = *(var as *const u32);
        if vtype != GDEXTENSION_VARIANT_TYPE_NIL {
            let destroy_ptr = VARIANT_DESTROY.load(Ordering::Relaxed);
            if !destroy_ptr.is_null() {
                let destroy_fn: FnVariantDestroy = std::mem::transmute(destroy_ptr);
                destroy_fn(var);
            }
            // Only reset the 4-byte `Variant::Type` tag (never write past `sizeof(Variant)`,
            // which is 24 bytes in float32 builds / 40 bytes in double builds).
            *(var as *mut u32) = GDEXTENSION_VARIANT_TYPE_NIL;
        }
    }
}

pub unsafe fn variant_to_rust_string(var: GDExtensionConstVariantPtr) -> String {
    if var.is_null() {
        return String::new();
    }
    let stringify_ptr = VARIANT_STRINGIFY.load(Ordering::Relaxed);
    if stringify_ptr.is_null() {
        return String::new();
    }
    let stringify_fn: FnVariantStringify = std::mem::transmute(stringify_ptr);

    let mut godot_str: usize = 0;
    stringify_fn(var, &mut godot_str as *mut _ as *mut c_void);
    let res = string_ptr_to_rust_string(&godot_str as *const _ as *const c_void);

    let destr_ptr = STRING_DESTRUCTOR.load(Ordering::Relaxed);
    if !destr_ptr.is_null() {
        let destr_fn: unsafe extern "C" fn(*mut c_void) = std::mem::transmute(destr_ptr);
        destr_fn(&mut godot_str as *mut _ as *mut c_void);
    }
    res
}

pub unsafe fn variant_from_string_name(r_dest: GDExtensionVariantPtr, sn: GDExtensionConstStringNamePtr) {
    if let Some(ctor) = get_cached_from_type_ctor(GDEXTENSION_VARIANT_TYPE_STRING_NAME) {
        ctor(r_dest, sn);
        return;
    }
    variant_new_nil(r_dest);
}

pub unsafe fn string_name_to_string(sn: GDExtensionConstStringNamePtr) -> String {
    if sn.is_null() {
        return String::new();
    }
    let mut vb = VariantBuffer::zeroed();
    variant_from_string_name(vb.data.as_mut_ptr() as *mut c_void, sn);
    variant_to_rust_string(vb.data.as_ptr() as *const c_void)
}

pub unsafe fn variant_to_basis(var: GDExtensionConstVariantPtr) -> [f32; 9] {
    let mut basis = [
        1.0f32, 0.0, 0.0,
        0.0, 1.0, 0.0,
        0.0, 0.0, 1.0,
    ];
    if !var.is_null() {
        if let Some(ctor) = get_cached_to_type_ctor(GDEXTENSION_VARIANT_TYPE_BASIS) {
            ctor(basis.as_mut_ptr() as *mut c_void, var as *mut c_void);
        }
    }
    basis
}

pub unsafe fn variant_from_basis(r_dest: GDExtensionVariantPtr, basis: &[f32; 9]) {
    if let Some(ctor) = get_cached_from_type_ctor(GDEXTENSION_VARIANT_TYPE_BASIS) {
        ctor(r_dest, basis.as_ptr() as *const c_void);
        return;
    }
    variant_new_nil(r_dest);
}

// ============================================================
// PhysicsDirectBodyState3D FFI Helpers
// ============================================================

pub unsafe fn state_get_transform(state_obj: GDExtensionObjectPtr) -> [f32; 12] {
    let mb = METHOD_STATE_GET_TRANSFORM.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut trans = [
            1.0f32, 0.0, 0.0,
            0.0, 1.0, 0.0,
            0.0, 0.0, 1.0,
            0.0, 0.0, 0.0,
        ];
        ptrcall_fn(mb as *mut c_void, state_obj, std::ptr::null(), trans.as_mut_ptr() as *mut c_void);
        return trans;
    }
    let mut ret_var = VariantBuffer::zeroed();
    call_object_method_ret_var(state_obj, "get_transform", &[], ret_var.data.as_mut_ptr() as *mut c_void);
    variant_to_transform3d(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn state_set_transform(state_obj: GDExtensionObjectPtr, trans: &[f32; 12]) {
    let mb = METHOD_STATE_SET_TRANSFORM.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [trans.as_ptr() as *const c_void];
        ptrcall_fn(mb as *mut c_void, state_obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut trans_var = VariantBuffer::zeroed();
    variant_from_transform3d(trans_var.data.as_mut_ptr() as *mut c_void, trans);
    let args = [trans_var.data.as_ptr() as *const c_void];
    call_object_method_void(state_obj, "set_transform", &args);
}

pub unsafe fn state_get_linear_velocity(state_obj: GDExtensionObjectPtr) -> [f32; 3] {
    let mb = METHOD_STATE_GET_LINEAR_VELOCITY.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret = [0.0f32; 3];
        ptrcall_fn(mb as *mut c_void, state_obj, std::ptr::null(), ret.as_mut_ptr() as *mut c_void);
        return ret;
    }
    call_object_method_ret_vector3(state_obj, "get_linear_velocity")
}

pub unsafe fn state_set_linear_velocity(state_obj: GDExtensionObjectPtr, vel: [f32; 3]) {
    let mb = METHOD_STATE_SET_LINEAR_VELOCITY.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [&vel as *const _ as *const c_void];
        ptrcall_fn(mb as *mut c_void, state_obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut vel_var = VariantBuffer::zeroed();
    variant_from_vector3(vel_var.data.as_mut_ptr() as *mut c_void, vel);
    let args = [vel_var.data.as_ptr() as *const c_void];
    call_object_method_void(state_obj, "set_linear_velocity", &args);
}

pub unsafe fn state_get_angular_velocity(state_obj: GDExtensionObjectPtr) -> [f32; 3] {
    let mb = METHOD_STATE_GET_ANGULAR_VELOCITY.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret = [0.0f32; 3];
        ptrcall_fn(mb as *mut c_void, state_obj, std::ptr::null(), ret.as_mut_ptr() as *mut c_void);
        return ret;
    }
    call_object_method_ret_vector3(state_obj, "get_angular_velocity")
}

pub unsafe fn state_set_angular_velocity(state_obj: GDExtensionObjectPtr, vel: [f32; 3]) {
    let mb = METHOD_STATE_SET_ANGULAR_VELOCITY.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [&vel as *const _ as *const c_void];
        ptrcall_fn(mb as *mut c_void, state_obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut vel_var = VariantBuffer::zeroed();
    variant_from_vector3(vel_var.data.as_mut_ptr() as *mut c_void, vel);
    let args = [vel_var.data.as_ptr() as *const c_void];
    call_object_method_void(state_obj, "set_angular_velocity", &args);
}

pub unsafe fn state_get_contact_count(state_obj: GDExtensionObjectPtr) -> i32 {
    let mb = METHOD_STATE_GET_CONTACT_COUNT.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret: i64 = 0;
        ptrcall_fn(mb as *mut c_void, state_obj, std::ptr::null(), &mut ret as *mut i64 as *mut c_void);
        return ret as i32;
    }
    call_object_method_ret_int(state_obj, "get_contact_count") as i32
}

pub unsafe fn state_get_contact_local_shape(state_obj: GDExtensionObjectPtr, idx: i32) -> i32 {
    let mb = METHOD_STATE_GET_CONTACT_LOCAL_SHAPE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let idx_i64 = idx as i64;
        let args = [&idx_i64 as *const i64 as *const c_void];
        let mut ret: i64 = 0;
        ptrcall_fn(mb as *mut c_void, state_obj, args.as_ptr(), &mut ret as *mut i64 as *mut c_void);
        return ret as i32;
    }
    let mut idx_var = VariantBuffer::zeroed();
    variant_from_int(idx_var.data.as_mut_ptr() as *mut c_void, idx as i64);
    let args = [idx_var.data.as_ptr() as *const c_void];
    let mut ret_var = VariantBuffer::zeroed();
    call_object_method_ret_var(state_obj, "get_contact_local_shape", &args, ret_var.data.as_mut_ptr() as *mut c_void);
    variant_to_int(ret_var.data.as_ptr() as *const c_void) as i32
}

pub unsafe fn state_get_contact_impulse(state_obj: GDExtensionObjectPtr, idx: i32) -> [f32; 3] {
    let mb = METHOD_STATE_GET_CONTACT_IMPULSE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let idx_i64 = idx as i64;
        let args = [&idx_i64 as *const i64 as *const c_void];
        let mut ret = [0.0f32; 3];
        ptrcall_fn(mb as *mut c_void, state_obj, args.as_ptr(), ret.as_mut_ptr() as *mut c_void);
        return ret;
    }
    let mut idx_var = VariantBuffer::zeroed();
    variant_from_int(idx_var.data.as_mut_ptr() as *mut c_void, idx as i64);
    let args = [idx_var.data.as_ptr() as *const c_void];
    let mut ret_var = VariantBuffer::zeroed();
    call_object_method_ret_var(state_obj, "get_contact_impulse", &args, ret_var.data.as_mut_ptr() as *mut c_void);
    variant_to_vector3(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn state_get_contact_local_position(state_obj: GDExtensionObjectPtr, idx: i32) -> [f32; 3] {
    let mb = METHOD_STATE_GET_CONTACT_LOCAL_POSITION.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let idx_i64 = idx as i64;
        let args = [&idx_i64 as *const i64 as *const c_void];
        let mut ret = [0.0f32; 3];
        ptrcall_fn(mb as *mut c_void, state_obj, args.as_ptr(), ret.as_mut_ptr() as *mut c_void);
        return ret;
    }
    let mut idx_var = VariantBuffer::zeroed();
    variant_from_int(idx_var.data.as_mut_ptr() as *mut c_void, idx as i64);
    let args = [idx_var.data.as_ptr() as *const c_void];
    let mut ret_var = VariantBuffer::zeroed();
    call_object_method_ret_var(state_obj, "get_contact_local_position", &args, ret_var.data.as_mut_ptr() as *mut c_void);
    variant_to_vector3(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn state_get_contact_local_normal(state_obj: GDExtensionObjectPtr, idx: i32) -> [f32; 3] {
    let mb = METHOD_STATE_GET_CONTACT_LOCAL_NORMAL.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let idx_i64 = idx as i64;
        let args = [&idx_i64 as *const i64 as *const c_void];
        let mut ret = [0.0f32; 3];
        ptrcall_fn(mb as *mut c_void, state_obj, args.as_ptr(), ret.as_mut_ptr() as *mut c_void);
        return ret;
    }
    let mut idx_var = VariantBuffer::zeroed();
    variant_from_int(idx_var.data.as_mut_ptr() as *mut c_void, idx as i64);
    let args = [idx_var.data.as_ptr() as *const c_void];
    let mut ret_var = VariantBuffer::zeroed();
    call_object_method_ret_var(state_obj, "get_contact_local_normal", &args, ret_var.data.as_mut_ptr() as *mut c_void);
    variant_to_vector3(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn state_get_contact_collider_position(state_obj: GDExtensionObjectPtr, idx: i32) -> [f32; 3] {
    let mb = METHOD_STATE_GET_CONTACT_COLLIDER_POSITION.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let idx_i64 = idx as i64;
        let args = [&idx_i64 as *const i64 as *const c_void];
        let mut ret = [0.0f32; 3];
        ptrcall_fn(mb as *mut c_void, state_obj, args.as_ptr(), ret.as_mut_ptr() as *mut c_void);
        return ret;
    }
    let mut idx_var = VariantBuffer::zeroed();
    variant_from_int(idx_var.data.as_mut_ptr() as *mut c_void, idx as i64);
    let args = [idx_var.data.as_ptr() as *const c_void];
    let mut ret_var = VariantBuffer::zeroed();
    call_object_method_ret_var(state_obj, "get_contact_collider_position", &args, ret_var.data.as_mut_ptr() as *mut c_void);
    variant_to_vector3(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn state_get_contact_collider_velocity_at_position(state_obj: GDExtensionObjectPtr, idx: i32) -> [f32; 3] {
    let mb = METHOD_STATE_GET_CONTACT_COLLIDER_VELOCITY.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let idx_i64 = idx as i64;
        let args = [&idx_i64 as *const i64 as *const c_void];
        let mut ret = [0.0f32; 3];
        ptrcall_fn(mb as *mut c_void, state_obj, args.as_ptr(), ret.as_mut_ptr() as *mut c_void);
        return ret;
    }
    let mut idx_var = VariantBuffer::zeroed();
    variant_from_int(idx_var.data.as_mut_ptr() as *mut c_void, idx as i64);
    let args = [idx_var.data.as_ptr() as *const c_void];
    let mut ret_var = VariantBuffer::zeroed();
    call_object_method_ret_var(state_obj, "get_contact_collider_velocity_at_position", &args, ret_var.data.as_mut_ptr() as *mut c_void);
    variant_to_vector3(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn state_get_contact_collider_object(state_obj: GDExtensionObjectPtr, idx: i32) -> GDExtensionObjectPtr {
    let mb = METHOD_STATE_GET_CONTACT_COLLIDER_OBJECT.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let idx_i64 = idx as i64;
        let args = [&idx_i64 as *const i64 as *const c_void];
        let mut ret: GDExtensionObjectPtr = std::ptr::null_mut();
        ptrcall_fn(mb as *mut c_void, state_obj, args.as_ptr(), &mut ret as *mut _ as *mut c_void);
        return ret;
    }
    let mut idx_var = VariantBuffer::zeroed();
    variant_from_int(idx_var.data.as_mut_ptr() as *mut c_void, idx as i64);
    let args = [idx_var.data.as_ptr() as *const c_void];
    let mut ret_var = VariantBuffer::zeroed();
    call_object_method_ret_var(state_obj, "get_contact_collider_object", &args, ret_var.data.as_mut_ptr() as *mut c_void);
    variant_to_object(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn state_apply_central_impulse(state_obj: GDExtensionObjectPtr, impulse: [f32; 3]) {
    let mb = METHOD_STATE_APPLY_CENTRAL_IMPULSE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [&impulse as *const _ as *const c_void];
        ptrcall_fn(mb as *mut c_void, state_obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut var = VariantBuffer::zeroed();
    variant_from_vector3(var.data.as_mut_ptr() as *mut c_void, impulse);
    let args = [var.data.as_ptr() as *const c_void];
    call_object_method_void(state_obj, "apply_central_impulse", &args);
}

pub unsafe fn state_apply_central_force(state_obj: GDExtensionObjectPtr, force: [f32; 3]) {
    let mb = METHOD_STATE_APPLY_CENTRAL_FORCE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [&force as *const _ as *const c_void];
        ptrcall_fn(mb as *mut c_void, state_obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut var = VariantBuffer::zeroed();
    variant_from_vector3(var.data.as_mut_ptr() as *mut c_void, force);
    let args = [var.data.as_ptr() as *const c_void];
    call_object_method_void(state_obj, "apply_central_force", &args);
}

pub unsafe fn state_apply_torque(state_obj: GDExtensionObjectPtr, torque: [f32; 3]) {
    let mb = METHOD_STATE_APPLY_TORQUE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [&torque as *const _ as *const c_void];
        ptrcall_fn(mb as *mut c_void, state_obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut var = VariantBuffer::zeroed();
    variant_from_vector3(var.data.as_mut_ptr() as *mut c_void, torque);
    let args = [var.data.as_ptr() as *const c_void];
    call_object_method_void(state_obj, "apply_torque", &args);
}

pub unsafe fn state_get_inverse_inertia_tensor(state_obj: GDExtensionObjectPtr) -> [f32; 9] {
    let mb = METHOD_STATE_GET_INVERSE_INERTIA_TENSOR.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret = [
            1.0f32, 0.0, 0.0,
            0.0, 1.0, 0.0,
            0.0, 0.0, 1.0,
        ];
        ptrcall_fn(mb as *mut c_void, state_obj, std::ptr::null(), ret.as_mut_ptr() as *mut c_void);
        return ret;
    }
    let mut ret_var = VariantBuffer::zeroed();
    call_object_method_ret_var(state_obj, "get_inverse_inertia_tensor", &[], ret_var.data.as_mut_ptr() as *mut c_void);
    variant_to_basis(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn state_get_total_gravity(state_obj: GDExtensionObjectPtr) -> [f32; 3] {
    let mb = METHOD_STATE_GET_TOTAL_GRAVITY.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret = [0.0f32; 3];
        ptrcall_fn(mb as *mut c_void, state_obj, std::ptr::null(), ret.as_mut_ptr() as *mut c_void);
        return ret;
    }
    call_object_method_ret_vector3(state_obj, "get_total_gravity")
}

pub unsafe fn state_get_inverse_mass(state_obj: GDExtensionObjectPtr) -> f32 {
    let mb = METHOD_STATE_GET_INVERSE_MASS.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret: f64 = 0.0;
        ptrcall_fn(mb as *mut c_void, state_obj, std::ptr::null(), &mut ret as *mut f64 as *mut c_void);
        return ret as f32;
    }
    call_object_method_ret_float(state_obj, "get_inverse_mass") as f32
}

pub unsafe fn state_get_step(state_obj: GDExtensionObjectPtr) -> f64 {
    let mb = METHOD_STATE_GET_STEP.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !state_obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret: f64 = 0.0;
        ptrcall_fn(mb as *mut c_void, state_obj, std::ptr::null(), &mut ret as *mut f64 as *mut c_void);
        return ret;
    }
    call_object_method_ret_float(state_obj, "get_step")
}

pub unsafe fn array_append(arr: GDExtensionVariantPtr, item: GDExtensionConstVariantPtr) {
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() || arr.is_null() || item.is_null() {
        return;
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    static METHOD_APPEND: OnceLock<ManagedStringName> = OnceLock::new();
    let method_sn = METHOD_APPEND.get_or_init(|| ManagedStringName::new("append"));
    let mut ret_var = VariantBuffer::zeroed();
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };
    let args = [item];
    call_fn(
        arr,
        method_sn.as_ptr(),
        args.as_ptr(),
        1,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );
}

pub unsafe fn dictionary_set(dict: GDExtensionVariantPtr, key: &str, val: GDExtensionConstVariantPtr) {
    if dict.is_null() || val.is_null() {
        return;
    }
    let dict_get_internal_ptr = DICTIONARY_GET_INTERNAL_PTR.load(Ordering::Relaxed);
    let dict_op_idx_ptr = DICTIONARY_OPERATOR_INDEX.load(Ordering::Relaxed);
    if !dict_get_internal_ptr.is_null()
        && !dict_op_idx_ptr.is_null()
        && variant_get_type(dict) == GDEXTENSION_VARIANT_TYPE_DICTIONARY
    {
        let get_dict_ptr: unsafe extern "C" fn(GDExtensionVariantPtr) -> *mut c_void =
            std::mem::transmute(dict_get_internal_ptr);
        let dict_op_idx: FnDictionaryOperatorIndex = std::mem::transmute(dict_op_idx_ptr);
        let dict_self = get_dict_ptr(dict);
        if !dict_self.is_null() {
            let mut key_var = VariantBuffer::zeroed();
            variant_from_string(key_var.data.as_mut_ptr() as *mut c_void, key);
            let slot = dict_op_idx(dict_self, key_var.data.as_ptr() as GDExtensionConstVariantPtr);
            if !slot.is_null() {
                variant_destroy(slot);
                variant_copy(slot, val);
                return;
            }
        }
    }

    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() {
        return;
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    let mut key_var = VariantBuffer::zeroed();
    variant_from_string(key_var.data.as_mut_ptr() as *mut c_void, key);
    let args = [
        key_var.data.as_ptr() as GDExtensionConstVariantPtr,
        val,
    ];
    let m_sn_ptr = get_cached_string_name("set");
    let mut ret_var = VariantBuffer::zeroed();
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };
    call_fn(
        dict,
        m_sn_ptr as *const c_void,
        args.as_ptr(),
        2,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );
}

pub unsafe fn object_get_meta(obj: GDExtensionObjectPtr, name: &str) -> GDExtensionObjectPtr {
    if obj.is_null() {
        return std::ptr::null_mut();
    }
    let mut name_var = VariantBuffer::zeroed();
    let sn_ptr = get_cached_string_name(name);
    variant_from_string_name(name_var.data.as_mut_ptr() as *mut c_void, sn_ptr);
    let args = [name_var.data.as_ptr() as GDExtensionConstVariantPtr];
    let mut ret_var = VariantBuffer::zeroed();
    call_object_method_ret_var(obj, "get_meta", &args, ret_var.data.as_mut_ptr() as *mut c_void);
    variant_to_object(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn object_set_meta(obj: GDExtensionObjectPtr, name: &str, val: GDExtensionObjectPtr) {
    if obj.is_null() {
        return;
    }
    let mut name_var = VariantBuffer::zeroed();
    let sn_ptr = get_cached_string_name(name);
    variant_from_string_name(name_var.data.as_mut_ptr() as *mut c_void, sn_ptr);
    let mut val_var = VariantBuffer::zeroed();
    variant_from_object(val_var.data.as_mut_ptr() as *mut c_void, val);
    let args = [
        name_var.data.as_ptr() as GDExtensionConstVariantPtr,
        val_var.data.as_ptr() as GDExtensionConstVariantPtr,
    ];
    call_object_method_void(obj, "set_meta", &args);
}

pub unsafe fn collision_object_shape_find_owner(obj: GDExtensionObjectPtr, shape_index: i32) -> u32 {
    if obj.is_null() {
        return 0;
    }
    let mb = METHOD_COLLISION_OBJECT_SHAPE_FIND_OWNER.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let idx_i64 = shape_index as i64;
        let args = [&idx_i64 as *const i64 as *const c_void];
        let mut ret: i64 = 0;
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), &mut ret as *mut i64 as *mut c_void);
        return ret as u32;
    }
    let mut idx_var = VariantBuffer::zeroed();
    variant_from_int(idx_var.data.as_mut_ptr() as *mut c_void, shape_index as i64);
    let args = [idx_var.data.as_ptr() as GDExtensionConstVariantPtr];
    let mut ret_var = VariantBuffer::zeroed();
    call_object_method_ret_var(obj, "shape_find_owner", &args, ret_var.data.as_mut_ptr() as *mut c_void);
    variant_to_int(ret_var.data.as_ptr() as *const c_void) as u32
}

pub unsafe fn collision_object_shape_owner_get_owner(obj: GDExtensionObjectPtr, owner_id: u32) -> GDExtensionObjectPtr {
    if obj.is_null() {
        return std::ptr::null_mut();
    }
    let mb = METHOD_COLLISION_OBJECT_SHAPE_OWNER_GET_OWNER.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let id_i64 = owner_id as i64;
        let args = [&id_i64 as *const i64 as *const c_void];
        let mut ret: GDExtensionObjectPtr = std::ptr::null_mut();
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), &mut ret as *mut GDExtensionObjectPtr as *mut c_void);
        return ret;
    }
    let mut id_var = VariantBuffer::zeroed();
    variant_from_int(id_var.data.as_mut_ptr() as *mut c_void, owner_id as i64);
    let args = [id_var.data.as_ptr() as GDExtensionConstVariantPtr];
    let mut ret_var = VariantBuffer::zeroed();
    call_object_method_ret_var(obj, "shape_owner_get_owner", &args, ret_var.data.as_mut_ptr() as *mut c_void);
    variant_to_object(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn object_emit_signal_0(obj: GDExtensionObjectPtr, signal_name: &str) {
    if obj.is_null() {
        return;
    }
    let mut sig_var = VariantBuffer::zeroed();
    let sn_ptr = get_cached_string_name(signal_name);
    variant_from_string_name(sig_var.data.as_mut_ptr() as *mut c_void, sn_ptr);
    let args = [sig_var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "emit_signal", &args);
}

pub unsafe fn object_emit_signal_1(obj: GDExtensionObjectPtr, signal_name: &str, arg1: GDExtensionConstVariantPtr) {
    if obj.is_null() {
        return;
    }
    let mut sig_var = VariantBuffer::zeroed();
    let sn_ptr = get_cached_string_name(signal_name);
    variant_from_string_name(sig_var.data.as_mut_ptr() as *mut c_void, sn_ptr);
    let args = [
        sig_var.data.as_ptr() as GDExtensionConstVariantPtr,
        arg1,
    ];
    call_object_method_void(obj, "emit_signal", &args);
}

pub unsafe fn object_emit_signal_2(
    obj: GDExtensionObjectPtr,
    signal_name: &str,
    arg1: GDExtensionObjectPtr,
    arg2: GDExtensionObjectPtr,
) {
    if obj.is_null() {
        return;
    }
    let mut sig_var = VariantBuffer::zeroed();
    let sn_ptr = get_cached_string_name(signal_name);
    variant_from_string_name(sig_var.data.as_mut_ptr() as *mut c_void, sn_ptr);

    let mut v1 = VariantBuffer::zeroed();
    variant_from_object(v1.data.as_mut_ptr() as *mut c_void, arg1);
    let mut v2 = VariantBuffer::zeroed();
    variant_from_object(v2.data.as_mut_ptr() as *mut c_void, arg2);

    let args = [
        sig_var.data.as_ptr() as GDExtensionConstVariantPtr,
        v1.data.as_ptr() as GDExtensionConstVariantPtr,
        v2.data.as_ptr() as GDExtensionConstVariantPtr,
    ];
    call_object_method_void(obj, "emit_signal", &args);
}

pub unsafe fn object_emit_signal_4(
    obj: GDExtensionObjectPtr,
    signal_name: &str,
    arg1: GDExtensionObjectPtr,
    arg2: GDExtensionObjectPtr,
    arg3: GDExtensionObjectPtr,
    arg4: GDExtensionObjectPtr,
) {
    if obj.is_null() {
        return;
    }
    let mut sig_var = VariantBuffer::zeroed();
    let sn_ptr = get_cached_string_name(signal_name);
    variant_from_string_name(sig_var.data.as_mut_ptr() as *mut c_void, sn_ptr);

    let mut v1 = VariantBuffer::zeroed();
    variant_from_object(v1.data.as_mut_ptr() as *mut c_void, arg1);
    let mut v2 = VariantBuffer::zeroed();
    variant_from_object(v2.data.as_mut_ptr() as *mut c_void, arg2);
    let mut v3 = VariantBuffer::zeroed();
    variant_from_object(v3.data.as_mut_ptr() as *mut c_void, arg3);
    let mut v4 = VariantBuffer::zeroed();
    variant_from_object(v4.data.as_mut_ptr() as *mut c_void, arg4);

    let args = [
        sig_var.data.as_ptr() as GDExtensionConstVariantPtr,
        v1.data.as_ptr() as GDExtensionConstVariantPtr,
        v2.data.as_ptr() as GDExtensionConstVariantPtr,
        v3.data.as_ptr() as GDExtensionConstVariantPtr,
        v4.data.as_ptr() as GDExtensionConstVariantPtr,
    ];
    call_object_method_void(obj, "emit_signal", &args);
}

pub unsafe fn node3d_set_notify_transform(obj: GDExtensionObjectPtr, enable: bool) {
    if obj.is_null() {
        return;
    }
    let mb = METHOD_NODE3D_SET_NOTIFY_TRANSFORM.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let arg: u8 = if enable { 1 } else { 0 };
        let args = [&arg as *const u8 as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut b_var = VariantBuffer::zeroed();
    variant_from_bool(b_var.data.as_mut_ptr() as *mut c_void, enable);
    let args = [b_var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_notify_transform", &args);
}

pub unsafe fn node_get_child_count(node_obj: GDExtensionObjectPtr) -> i64 {
    if node_obj.is_null() {
        return 0;
    }
    let mb = METHOD_NODE_GET_CHILD_COUNT.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let include_internal: u8 = 0;
        let args = [&include_internal as *const u8 as *const c_void];
        let mut ret: i64 = 0;
        ptrcall_fn(mb as *mut c_void, node_obj, args.as_ptr(), &mut ret as *mut i64 as *mut c_void);
        return ret;
    }
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() {
        return 0;
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    let mut node_var = VariantBuffer::zeroed();
    variant_from_object(node_var.data.as_mut_ptr() as *mut c_void, node_obj);

    static METHOD_GET_CHILD_COUNT_SN: OnceLock<ManagedStringName> = OnceLock::new();
    let method_sn = METHOD_GET_CHILD_COUNT_SN.get_or_init(|| ManagedStringName::new("get_child_count"));
    let mut ret_var = VariantBuffer::zeroed();
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };

    call_fn(
        node_var.data.as_mut_ptr() as *mut c_void,
        method_sn.as_ptr(),
        std::ptr::null(),
        0,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );

    variant_to_int(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn node_get_child(node_obj: GDExtensionObjectPtr, idx: i64) -> GDExtensionObjectPtr {
    if node_obj.is_null() {
        return std::ptr::null_mut();
    }
    let mb = METHOD_NODE_GET_CHILD.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let include_internal: u8 = 0;
        let args = [
            &idx as *const i64 as *const c_void,
            &include_internal as *const u8 as *const c_void,
        ];
        let mut ret: GDExtensionObjectPtr = std::ptr::null_mut();
        ptrcall_fn(mb as *mut c_void, node_obj, args.as_ptr(), &mut ret as *mut GDExtensionObjectPtr as *mut c_void);
        return ret;
    }
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() {
        return std::ptr::null_mut();
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    let mut node_var = VariantBuffer::zeroed();
    variant_from_object(node_var.data.as_mut_ptr() as *mut c_void, node_obj);

    let mut idx_var = VariantBuffer::zeroed();
    variant_from_int(idx_var.data.as_mut_ptr() as *mut c_void, idx);

    let args = [idx_var.data.as_ptr() as GDExtensionConstVariantPtr];
    static METHOD_GET_CHILD_SN: OnceLock<ManagedStringName> = OnceLock::new();
    let method_sn = METHOD_GET_CHILD_SN.get_or_init(|| ManagedStringName::new("get_child"));
    let mut ret_var = VariantBuffer::zeroed();
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };

    call_fn(
        node_var.data.as_mut_ptr() as *mut c_void,
        method_sn.as_ptr(),
        args.as_ptr(),
        1,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );

    variant_to_object(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn node_get_node_or_null(node_obj: GDExtensionObjectPtr, path_var: GDExtensionConstVariantPtr) -> GDExtensionObjectPtr {
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() || node_obj.is_null() || path_var.is_null() {
        return std::ptr::null_mut();
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    let mut node_var = VariantBuffer::zeroed();
    variant_from_object(node_var.data.as_mut_ptr() as *mut c_void, node_obj);

    static METHOD_GET_NODE_OR_NULL: OnceLock<ManagedStringName> = OnceLock::new();
    let method_sn = METHOD_GET_NODE_OR_NULL.get_or_init(|| ManagedStringName::new("get_node_or_null"));
    let mut ret_var = VariantBuffer::zeroed();
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };
    let args = [path_var];

    call_fn(
        node_var.data.as_mut_ptr() as *mut c_void,
        method_sn.as_ptr(),
        args.as_ptr(),
        1,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );

    variant_to_object(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn node_get_node_or_null_str(node_obj: GDExtensionObjectPtr, path_str: &str) -> GDExtensionObjectPtr {
    if node_obj.is_null() || path_str.is_empty() {
        return std::ptr::null_mut();
    }
    let mut str_var = VariantBuffer::zeroed();
    variant_from_string(str_var.data.as_mut_ptr() as *mut c_void, path_str);
    node_get_node_or_null(node_obj, str_var.data.as_ptr() as GDExtensionConstVariantPtr)
}

pub unsafe fn construct_object(class_name: &str) -> GDExtensionObjectPtr {
    let construct_ptr = CLASSDB_CONSTRUCT_OBJECT.load(Ordering::Relaxed);
    if construct_ptr.is_null() {
        return std::ptr::null_mut();
    }
    let construct_fn: FnClassdbConstructObject = std::mem::transmute(construct_ptr);
    let sn_ptr = get_cached_string_name(class_name);
    construct_fn(sn_ptr)
}

/// An RAII guard holding an active Variant reference to a Godot `RefCounted` / `Resource` object.
///
/// ### Why this is critical:
/// In Godot, newly constructed `RefCounted` instances (shapes, queries, meshes, materials, etc.)
/// have an unreferenced count (0). Any GDExtension method call (`call_object_method_*`) internally
/// wraps the target in a temporary Variant (refcount -> 1) and destroys it on return (refcount -> 0),
/// which immediately calls `memdelete(this)`!
///
/// Holding `RefCountedGuard` ensures the object stays alive (refcount >= 1) until transferred to
/// an owning node or until the guard drops.
pub struct RefCountedGuard {
    pub object: GDExtensionObjectPtr,
    pub variant: VariantBuffer,
}

impl RefCountedGuard {
    pub fn new(obj: GDExtensionObjectPtr) -> Self {
        let mut vb = VariantBuffer::zeroed();
        if !obj.is_null() {
            unsafe {
                variant_from_object(vb.data.as_mut_ptr() as *mut c_void, obj);
            }
        }
        Self { object: obj, variant: vb }
    }
}

/// Constructs a new `RefCounted` / `Resource` object and returns it wrapped in a protective `RefCountedGuard`.
/// Returns `None` if construction failed.
pub unsafe fn construct_ref_counted(class_name: &str) -> Option<RefCountedGuard> {
    let obj = construct_object(class_name);
    if obj.is_null() {
        None
    } else {
        Some(RefCountedGuard::new(obj))
    }
}

pub unsafe fn node_add_child(parent_obj: GDExtensionObjectPtr, child_obj: GDExtensionObjectPtr) {
    node_add_child_obj(parent_obj, child_obj);
}

pub unsafe fn node_remove_child(parent_obj: GDExtensionObjectPtr, child_obj: GDExtensionObjectPtr) {
    node_remove_child_obj(parent_obj, child_obj);
}

pub unsafe fn call_object_method_void(
    obj: GDExtensionObjectPtr,
    method_name: &str,
    args: &[GDExtensionConstVariantPtr],
) {
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() || obj.is_null() {
        return;
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    let mut obj_var = VariantBuffer::zeroed();
    variant_from_object(obj_var.data.as_mut_ptr() as *mut c_void, obj);

    let m_sn_ptr = get_cached_string_name(method_name);
    let mut ret_var = VariantBuffer::zeroed();
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };

    call_fn(
        obj_var.data.as_mut_ptr() as *mut c_void,
        m_sn_ptr as *const c_void,
        if args.is_empty() { std::ptr::null() } else { args.as_ptr() },
        args.len() as i64,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );
}

pub unsafe fn call_object_method_ret_var(
    obj: GDExtensionObjectPtr,
    method_name: &str,
    args: &[GDExtensionConstVariantPtr],
    ret: GDExtensionVariantPtr,
) {
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() || obj.is_null() || ret.is_null() {
        if !ret.is_null() {
            variant_new_nil(ret);
        }
        return;
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    let mut obj_var = VariantBuffer::zeroed();
    variant_from_object(obj_var.data.as_mut_ptr() as *mut c_void, obj);

    let m_sn_ptr = get_cached_string_name(method_name);
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };

    call_fn(
        obj_var.data.as_mut_ptr() as *mut c_void,
        m_sn_ptr as *const c_void,
        if args.is_empty() { std::ptr::null() } else { args.as_ptr() },
        args.len() as i64,
        ret,
        &mut err,
    );
}

pub unsafe fn call_object_method_ret_int(obj: GDExtensionObjectPtr, method_name: &str) -> i64 {
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() || obj.is_null() {
        return 0;
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    let mut obj_var = VariantBuffer::zeroed();
    variant_from_object(obj_var.data.as_mut_ptr() as *mut c_void, obj);

    let m_sn_ptr = get_cached_string_name(method_name);
    let mut ret_var = VariantBuffer::zeroed();
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };

    call_fn(
        obj_var.data.as_mut_ptr() as *mut c_void,
        m_sn_ptr as *const c_void,
        std::ptr::null(),
        0,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );

    variant_to_int(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn call_object_method_ret_bool(obj: GDExtensionObjectPtr, method_name: &str) -> bool {
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() || obj.is_null() {
        return false;
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    let mut obj_var = VariantBuffer::zeroed();
    variant_from_object(obj_var.data.as_mut_ptr() as *mut c_void, obj);

    let m_sn_ptr = get_cached_string_name(method_name);
    let mut ret_var = VariantBuffer::zeroed();
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };

    call_fn(
        obj_var.data.as_mut_ptr() as *mut c_void,
        m_sn_ptr as *const c_void,
        std::ptr::null(),
        0,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );

    variant_to_bool(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn call_object_callv(
    obj: GDExtensionObjectPtr,
    method_name_var: GDExtensionConstVariantPtr,
    args_array_var: GDExtensionConstVariantPtr,
) {
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() || obj.is_null() {
        return;
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    let mut obj_var = VariantBuffer::zeroed();
    variant_from_object(obj_var.data.as_mut_ptr() as *mut c_void, obj);

    static METHOD_CALLV: OnceLock<ManagedStringName> = OnceLock::new();
    let method_sn = METHOD_CALLV.get_or_init(|| ManagedStringName::new("callv"));
    let mut ret_var = VariantBuffer::zeroed();
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };
    let args = [method_name_var, args_array_var];

    call_fn(
        obj_var.data.as_mut_ptr() as *mut c_void,
        method_sn.as_ptr(),
        args.as_ptr(),
        2,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );
}

pub unsafe fn array_size(arr: GDExtensionConstVariantPtr) -> i64 {
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() || arr.is_null() {
        return 0;
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    static METHOD_SIZE: OnceLock<ManagedStringName> = OnceLock::new();
    let method_sn = METHOD_SIZE.get_or_init(|| ManagedStringName::new("size"));
    let mut ret_var = VariantBuffer::zeroed();
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };
    call_fn(
        arr as *mut c_void,
        method_sn.as_ptr(),
        std::ptr::null(),
        0,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );
    variant_to_int(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn array_has(arr: GDExtensionConstVariantPtr, item: GDExtensionConstVariantPtr) -> bool {
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() || arr.is_null() || item.is_null() {
        return false;
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    static METHOD_HAS: OnceLock<ManagedStringName> = OnceLock::new();
    let method_sn = METHOD_HAS.get_or_init(|| ManagedStringName::new("has"));
    let mut ret_var = VariantBuffer::zeroed();
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };
    let args = [item];
    call_fn(
        arr as *mut c_void,
        method_sn.as_ptr(),
        args.as_ptr(),
        1,
        ret_var.data.as_mut_ptr() as *mut c_void,
        &mut err,
    );
    variant_to_bool(ret_var.data.as_ptr() as *const c_void)
}

pub unsafe fn array_get(arr: GDExtensionConstVariantPtr, index: i64, ret: GDExtensionVariantPtr) -> bool {
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if call_ptr.is_null() || arr.is_null() || ret.is_null() {
        return false;
    }
    let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
    static METHOD_GET: OnceLock<ManagedStringName> = OnceLock::new();
    let method_sn = METHOD_GET.get_or_init(|| ManagedStringName::new("get"));
    let mut idx_var = VariantBuffer::zeroed();
    variant_from_int(idx_var.data.as_mut_ptr() as *mut c_void, index);
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };
    let args = [idx_var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_fn(
        arr as *mut c_void,
        method_sn.as_ptr(),
        args.as_ptr(),
        1,
        ret,
        &mut err,
    );
    err.error == 0
}

pub unsafe fn variant_array_to_object_ptrs(arr: GDExtensionConstVariantPtr) -> Vec<GDExtensionObjectPtr> {
    let sz = array_size(arr);
    let mut vec = Vec::with_capacity(sz.max(0) as usize);
    for i in 0..sz {
        let mut item_var = VariantBuffer::zeroed();
        if array_get(arr, i, item_var.data.as_mut_ptr() as *mut c_void) {
            let obj = variant_to_object(item_var.data.as_ptr() as *const c_void);
            if !obj.is_null() {
                vec.push(obj);
            }
        }
    }
    vec
}

// ============================================================
// Zero-copy Packed*Array raw buffer readers
// ============================================================

#[inline(always)]
unsafe fn packed_array_size_via_method(size_slot: &AtomicPtr<()>, p_self: GDExtensionConstTypePtr) -> usize {
    if p_self.is_null() {
        return 0;
    }
    let fn_ptr = size_slot.load(Ordering::Relaxed);
    if fn_ptr.is_null() {
        return 0;
    }
    let size_fn: FnVariantPtrBuiltinMethod = std::mem::transmute(fn_ptr);
    let mut len: i64 = 0;
    size_fn(
        p_self as GDExtensionTypePtr,
        std::ptr::null(),
        &mut len as *mut i64 as GDExtensionTypePtr,
        0,
    );
    if len > 0 { len as usize } else { 0 }
}

#[inline(always)]
pub unsafe fn packed_byte_array_size(p_self: GDExtensionConstTypePtr) -> usize {
    packed_array_size_via_method(&PACKED_BYTE_SIZE_METHOD, p_self)
}

#[inline(always)]
pub unsafe fn packed_int32_array_size(p_self: GDExtensionConstTypePtr) -> usize {
    packed_array_size_via_method(&PACKED_INT32_SIZE_METHOD, p_self)
}

#[inline(always)]
pub unsafe fn packed_float32_array_size(p_self: GDExtensionConstTypePtr) -> usize {
    packed_array_size_via_method(&PACKED_FLOAT32_SIZE_METHOD, p_self)
}

#[inline(always)]
pub unsafe fn packed_vector2_array_size(p_self: GDExtensionConstTypePtr) -> usize {
    packed_array_size_via_method(&PACKED_VECTOR2_SIZE_METHOD, p_self)
}

#[inline(always)]
pub unsafe fn packed_vector3_array_size(p_self: GDExtensionConstTypePtr) -> usize {
    packed_array_size_via_method(&PACKED_VECTOR3_SIZE_METHOD, p_self)
}

/// Zero-copy slice over a `PackedByteArray` passed via `ptrcall` (`GDExtensionConstTypePtr`).
#[inline]
pub unsafe fn packed_byte_array_as_slice<'a>(p_self: GDExtensionConstTypePtr) -> &'a [u8] {
    let len = packed_byte_array_size(p_self);
    if len == 0 {
        return &[];
    }
    let idx_ptr = PACKED_BYTE_OPERATOR_INDEX_CONST.load(Ordering::Relaxed);
    if idx_ptr.is_null() {
        return &[];
    }
    let idx_fn: FnPackedByteIndexConst = std::mem::transmute(idx_ptr);
    let data = idx_fn(p_self, 0);
    if data.is_null() { &[] } else { std::slice::from_raw_parts(data, len) }
}

/// Zero-copy slice over a `PackedInt32Array` passed via `ptrcall` (`GDExtensionConstTypePtr`).
#[inline]
pub unsafe fn packed_int32_array_as_slice<'a>(p_self: GDExtensionConstTypePtr) -> &'a [i32] {
    let len = packed_int32_array_size(p_self);
    if len == 0 {
        return &[];
    }
    let idx_ptr = PACKED_INT32_OPERATOR_INDEX_CONST.load(Ordering::Relaxed);
    if idx_ptr.is_null() {
        return &[];
    }
    let idx_fn: FnPackedInt32IndexConst = std::mem::transmute(idx_ptr);
    let data = idx_fn(p_self, 0);
    if data.is_null() { &[] } else { std::slice::from_raw_parts(data, len) }
}

/// Zero-copy slice over a `PackedFloat32Array` passed via `ptrcall` (`GDExtensionConstTypePtr`).
#[inline]
pub unsafe fn packed_float32_array_as_slice<'a>(p_self: GDExtensionConstTypePtr) -> &'a [f32] {
    let len = packed_float32_array_size(p_self);
    if len == 0 {
        return &[];
    }
    let idx_ptr = PACKED_FLOAT32_OPERATOR_INDEX_CONST.load(Ordering::Relaxed);
    if idx_ptr.is_null() {
        return &[];
    }
    let idx_fn: FnPackedFloat32IndexConst = std::mem::transmute(idx_ptr);
    let data = idx_fn(p_self, 0);
    if data.is_null() { &[] } else { std::slice::from_raw_parts(data, len) }
}

/// Zero-copy slice over a `PackedVector2Array` passed via `ptrcall` (`GDExtensionConstTypePtr`).
#[inline]
pub unsafe fn packed_vector2_array_as_slice<'a>(p_self: GDExtensionConstTypePtr) -> &'a [[f32; 2]] {
    let len = packed_vector2_array_size(p_self);
    if len == 0 {
        return &[];
    }
    let idx_ptr = PACKED_VECTOR2_OPERATOR_INDEX_CONST.load(Ordering::Relaxed);
    if idx_ptr.is_null() {
        return &[];
    }
    let idx_fn: FnPackedVector2IndexConst = std::mem::transmute(idx_ptr);
    let data = idx_fn(p_self, 0);
    if data.is_null() { &[] } else { std::slice::from_raw_parts(data, len) }
}

/// Zero-copy slice over a `PackedVector3Array` passed via `ptrcall` (`GDExtensionConstTypePtr`).
#[inline]
pub unsafe fn packed_vector3_array_as_slice<'a>(p_self: GDExtensionConstTypePtr) -> &'a [[f32; 3]] {
    let len = packed_vector3_array_size(p_self);
    if len == 0 {
        return &[];
    }
    let idx_ptr = PACKED_VECTOR3_OPERATOR_INDEX_CONST.load(Ordering::Relaxed);
    if idx_ptr.is_null() {
        return &[];
    }
    let idx_fn: FnPackedVector3IndexConst = std::mem::transmute(idx_ptr);
    let data = idx_fn(p_self, 0);
    if data.is_null() { &[] } else { std::slice::from_raw_parts(data, len) }
}

#[inline(always)]
unsafe fn packed_array_resize_via_method(
    resize_slot: &AtomicPtr<()>,
    p_self: GDExtensionTypePtr,
    new_len: usize,
) -> bool {
    if p_self.is_null() {
        return false;
    }
    let fn_ptr = resize_slot.load(Ordering::Relaxed);
    if fn_ptr.is_null() {
        return false;
    }
    let resize_fn: FnVariantPtrBuiltinMethod = std::mem::transmute(fn_ptr);
    let len_i64: i64 = new_len as i64;
    let args = [&len_i64 as *const i64 as GDExtensionConstTypePtr];
    let mut err: i64 = 0;
    resize_fn(
        p_self,
        args.as_ptr(),
        &mut err as *mut i64 as GDExtensionTypePtr,
        1,
    );
    err == 0
}

#[inline]
pub unsafe fn packed_byte_array_write_slice(p_self: GDExtensionTypePtr, data: &[u8]) {
    if p_self.is_null() || !packed_array_resize_via_method(&PACKED_BYTE_RESIZE_METHOD, p_self, data.len()) {
        return;
    }
    if data.is_empty() {
        return;
    }
    let idx_ptr = PACKED_BYTE_OPERATOR_INDEX.load(Ordering::Relaxed);
    if idx_ptr.is_null() {
        return;
    }
    let idx_fn: FnPackedByteIndex = std::mem::transmute(idx_ptr);
    let dst = idx_fn(p_self, 0);
    if !dst.is_null() {
        std::ptr::copy_nonoverlapping(data.as_ptr(), dst, data.len());
    }
}

#[inline]
pub unsafe fn packed_int32_array_write_slice(p_self: GDExtensionTypePtr, data: &[i32]) {
    if p_self.is_null() || !packed_array_resize_via_method(&PACKED_INT32_RESIZE_METHOD, p_self, data.len()) {
        return;
    }
    if data.is_empty() {
        return;
    }
    let idx_ptr = PACKED_INT32_OPERATOR_INDEX.load(Ordering::Relaxed);
    if idx_ptr.is_null() {
        return;
    }
    let idx_fn: FnPackedInt32Index = std::mem::transmute(idx_ptr);
    let dst = idx_fn(p_self, 0);
    if !dst.is_null() {
        std::ptr::copy_nonoverlapping(data.as_ptr(), dst, data.len());
    }
}

#[inline]
pub unsafe fn packed_float32_array_write_slice(p_self: GDExtensionTypePtr, data: &[f32]) {
    if p_self.is_null() || !packed_array_resize_via_method(&PACKED_FLOAT32_RESIZE_METHOD, p_self, data.len()) {
        return;
    }
    if data.is_empty() {
        return;
    }
    let idx_ptr = PACKED_FLOAT32_OPERATOR_INDEX.load(Ordering::Relaxed);
    if idx_ptr.is_null() {
        return;
    }
    let idx_fn: FnPackedFloat32Index = std::mem::transmute(idx_ptr);
    let dst = idx_fn(p_self, 0);
    if !dst.is_null() {
        std::ptr::copy_nonoverlapping(data.as_ptr(), dst, data.len());
    }
}

#[inline]
pub unsafe fn packed_vector2_array_write_slice(p_self: GDExtensionTypePtr, data: &[[f32; 2]]) {
    if p_self.is_null() || !packed_array_resize_via_method(&PACKED_VECTOR2_RESIZE_METHOD, p_self, data.len()) {
        return;
    }
    if data.is_empty() {
        return;
    }
    let idx_ptr = PACKED_VECTOR2_OPERATOR_INDEX.load(Ordering::Relaxed);
    if idx_ptr.is_null() {
        return;
    }
    let idx_fn: FnPackedVector2Index = std::mem::transmute(idx_ptr);
    let dst = idx_fn(p_self, 0);
    if !dst.is_null() {
        std::ptr::copy_nonoverlapping(data.as_ptr(), dst, data.len());
    }
}

#[inline]
pub unsafe fn packed_vector3_array_write_slice(p_self: GDExtensionTypePtr, data: &[[f32; 3]]) {
    if p_self.is_null() || !packed_array_resize_via_method(&PACKED_VECTOR3_RESIZE_METHOD, p_self, data.len()) {
        return;
    }
    if data.is_empty() {
        return;
    }
    let idx_ptr = PACKED_VECTOR3_OPERATOR_INDEX.load(Ordering::Relaxed);
    if idx_ptr.is_null() {
        return;
    }
    let idx_fn: FnPackedVector3Index = std::mem::transmute(idx_ptr);
    let dst = idx_fn(p_self, 0);
    if !dst.is_null() {
        std::ptr::copy_nonoverlapping(data.as_ptr(), dst, data.len());
    }
}

#[inline(always)]
unsafe fn variant_internal_packed_ptr(
    var: GDExtensionConstVariantPtr,
    expected_type: u32,
    getter_slot: &AtomicPtr<()>,
) -> GDExtensionConstTypePtr {
    if var.is_null() || variant_get_type(var) != expected_type {
        return std::ptr::null();
    }
    let getter_ptr = getter_slot.load(Ordering::Relaxed);
    if getter_ptr.is_null() {
        return std::ptr::null();
    }
    let getter_fn: unsafe extern "C" fn(GDExtensionVariantPtr) -> *mut c_void = std::mem::transmute(getter_ptr);
    getter_fn(var as GDExtensionVariantPtr) as GDExtensionConstTypePtr
}

/// Zero-copy slice over a `PackedByteArray` stored inside a Godot `Variant`.
#[inline]
pub unsafe fn variant_packed_byte_array_as_slice<'a>(var: GDExtensionConstVariantPtr) -> &'a [u8] {
    let p = variant_internal_packed_ptr(var, GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY, &PACKED_BYTE_GET_INTERNAL_PTR);
    packed_byte_array_as_slice(p)
}

/// Zero-copy slice over a `PackedInt32Array` stored inside a Godot `Variant`.
#[inline]
pub unsafe fn variant_packed_int32_array_as_slice<'a>(var: GDExtensionConstVariantPtr) -> &'a [i32] {
    let p = variant_internal_packed_ptr(var, GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY, &PACKED_INT32_GET_INTERNAL_PTR);
    packed_int32_array_as_slice(p)
}

/// Zero-copy slice over a `PackedFloat32Array` stored inside a Godot `Variant`.
#[inline]
pub unsafe fn variant_packed_float32_array_as_slice<'a>(var: GDExtensionConstVariantPtr) -> &'a [f32] {
    let p = variant_internal_packed_ptr(var, GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT32_ARRAY, &PACKED_FLOAT32_GET_INTERNAL_PTR);
    packed_float32_array_as_slice(p)
}

/// Zero-copy slice over a `PackedVector2Array` stored inside a Godot `Variant`.
#[inline]
pub unsafe fn variant_packed_vector2_array_as_slice<'a>(var: GDExtensionConstVariantPtr) -> &'a [[f32; 2]] {
    let p = variant_internal_packed_ptr(var, GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR2_ARRAY, &PACKED_VECTOR2_GET_INTERNAL_PTR);
    packed_vector2_array_as_slice(p)
}

/// Zero-copy slice over a `PackedVector3Array` stored inside a Godot `Variant`.
#[inline]
pub unsafe fn variant_packed_vector3_array_as_slice<'a>(var: GDExtensionConstVariantPtr) -> &'a [[f32; 3]] {
    let p = variant_internal_packed_ptr(var, GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR3_ARRAY, &PACKED_VECTOR3_GET_INTERNAL_PTR);
    packed_vector3_array_as_slice(p)
}

#[inline(always)]
unsafe fn construct_empty_variant(r_dest: GDExtensionVariantPtr, vtype: u32) -> bool {
    let construct_ptr = VARIANT_CONSTRUCT.load(Ordering::Relaxed);
    if construct_ptr.is_null() || r_dest.is_null() {
        variant_new_nil(r_dest);
        return false;
    }
    let construct: FnVariantConstruct = std::mem::transmute(construct_ptr);
    let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };
    construct(vtype, r_dest, std::ptr::null(), 0, &mut err);
    err.error == 0
}

#[inline]
pub unsafe fn variant_from_packed_byte_array(r_dest: GDExtensionVariantPtr, data: &[u8]) {
    if !construct_empty_variant(r_dest, GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY) || data.is_empty() {
        return;
    }
    let p = variant_internal_packed_ptr(r_dest as GDExtensionConstVariantPtr, GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY, &PACKED_BYTE_GET_INTERNAL_PTR) as GDExtensionTypePtr;
    packed_byte_array_write_slice(p, data);
}

#[inline]
pub unsafe fn variant_from_packed_int32_array(r_dest: GDExtensionVariantPtr, data: &[i32]) {
    if !construct_empty_variant(r_dest, GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY) || data.is_empty() {
        return;
    }
    let p = variant_internal_packed_ptr(r_dest as GDExtensionConstVariantPtr, GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY, &PACKED_INT32_GET_INTERNAL_PTR) as GDExtensionTypePtr;
    packed_int32_array_write_slice(p, data);
}

#[inline]
pub unsafe fn variant_from_packed_float32_array(r_dest: GDExtensionVariantPtr, data: &[f32]) {
    if !construct_empty_variant(r_dest, GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT32_ARRAY) || data.is_empty() {
        return;
    }
    let p = variant_internal_packed_ptr(r_dest as GDExtensionConstVariantPtr, GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT32_ARRAY, &PACKED_FLOAT32_GET_INTERNAL_PTR) as GDExtensionTypePtr;
    packed_float32_array_write_slice(p, data);
}

#[inline]
pub unsafe fn variant_from_packed_vector2_array(r_dest: GDExtensionVariantPtr, data: &[[f32; 2]]) {
    if !construct_empty_variant(r_dest, GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR2_ARRAY) || data.is_empty() {
        return;
    }
    let p = variant_internal_packed_ptr(r_dest as GDExtensionConstVariantPtr, GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR2_ARRAY, &PACKED_VECTOR2_GET_INTERNAL_PTR) as GDExtensionTypePtr;
    packed_vector2_array_write_slice(p, data);
}

#[inline]
pub unsafe fn variant_from_packed_vector3_array(r_dest: GDExtensionVariantPtr, data: &[[f32; 3]]) {
    if !construct_empty_variant(r_dest, GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR3_ARRAY) || data.is_empty() {
        return;
    }
    let p = variant_internal_packed_ptr(r_dest as GDExtensionConstVariantPtr, GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR3_ARRAY, &PACKED_VECTOR3_GET_INTERNAL_PTR) as GDExtensionTypePtr;
    packed_vector3_array_write_slice(p, data);
}

pub unsafe fn variant_from_transform3d(r_dest: GDExtensionVariantPtr, trans: &[f32; 12]) {
    if let Some(ctor) = get_cached_from_type_ctor(GDEXTENSION_VARIANT_TYPE_TRANSFORM3D) {
        ctor(r_dest, trans.as_ptr() as *const c_void);
        return;
    }
    variant_new_nil(r_dest);
}

pub unsafe fn node3d_set_global_transform(obj: GDExtensionObjectPtr, trans: &[f32; 12]) {
    let mb = METHOD_NODE3D_SET_GLOBAL_TRANSFORM.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [trans.as_ptr() as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut trans_var = VariantBuffer::zeroed();
    variant_from_transform3d(trans_var.data.as_mut_ptr() as *mut c_void, trans);
    let args = [trans_var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_global_transform", &args);
}

pub unsafe fn node3d_set_global_position(obj: GDExtensionObjectPtr, pos: &[f32; 3]) {
    let mb = METHOD_NODE3D_SET_GLOBAL_POSITION.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [pos.as_ptr() as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    if obj.is_null() {
        return;
    }
    let mut var = VariantBuffer::zeroed();
    variant_from_vector3(var.data.as_mut_ptr() as *mut c_void, *pos);
    let args = [var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_global_position", &args);
}

pub unsafe fn node3d_get_global_position(obj: GDExtensionObjectPtr) -> [f32; 3] {
    let mb = METHOD_NODE3D_GET_GLOBAL_POSITION.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut pos = [0.0f32; 3];
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), pos.as_mut_ptr() as *mut c_void);
        return pos;
    }
    let trans = node3d_get_global_transform(obj);
    [trans[9], trans[10], trans[11]]
}

pub unsafe fn node3d_get_transform(obj: GDExtensionObjectPtr) -> [f32; 12] {
    let mb = METHOD_NODE3D_GET_TRANSFORM.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut trans = [
            1.0f32, 0.0, 0.0,
            0.0, 1.0, 0.0,
            0.0, 0.0, 1.0,
            0.0, 0.0, 0.0,
        ];
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), trans.as_mut_ptr() as *mut c_void);
        return trans;
    }
    let call_ptr = VARIANT_CALL.load(Ordering::Relaxed);
    if !call_ptr.is_null() && !obj.is_null() {
        let call_fn: FnVariantCall = std::mem::transmute(call_ptr);
        let mut node_var = VariantBuffer::zeroed();
        variant_from_object(node_var.data.as_mut_ptr() as *mut c_void, obj);
        let m_sn_ptr = get_cached_string_name("get_transform");
        let mut ret_var = VariantBuffer::zeroed();
        let mut err = GDExtensionCallError { error: 0, argument: 0, expected: 0 };
        call_fn(
            node_var.data.as_mut_ptr() as *mut c_void,
            m_sn_ptr as *const c_void,
            std::ptr::null(),
            0,
            ret_var.data.as_mut_ptr() as *mut c_void,
            &mut err,
        );
        return variant_to_transform3d(ret_var.data.as_ptr() as *const c_void);
    }
    [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0]
}

pub unsafe fn node3d_set_transform(obj: GDExtensionObjectPtr, trans: &[f32; 12]) {
    let mb = METHOD_NODE3D_SET_TRANSFORM.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() && !obj.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [trans.as_ptr() as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut trans_var = VariantBuffer::zeroed();
    variant_from_transform3d(trans_var.data.as_mut_ptr() as *mut c_void, trans);
    let args = [trans_var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_transform", &args);
}

pub unsafe fn node3d_set_scale(obj: GDExtensionObjectPtr, scale: [f32; 3]) {
    if obj.is_null() {
        return;
    }
    let mb = METHOD_NODE3D_SET_SCALE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [scale.as_ptr() as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut vec_var = VariantBuffer::zeroed();
    variant_from_vector3(vec_var.data.as_mut_ptr() as *mut c_void, scale);
    let args = [vec_var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_scale", &args);
}

pub unsafe fn node3d_get_rotation(obj: GDExtensionObjectPtr) -> [f32; 3] {
    if obj.is_null() {
        return [0.0; 3];
    }
    let mb = METHOD_NODE3D_GET_ROTATION.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut rot = [0.0f32; 3];
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), rot.as_mut_ptr() as *mut c_void);
        return rot;
    }
    call_object_method_ret_vector3(obj, "get_rotation")
}

pub unsafe fn node3d_set_rotation(obj: GDExtensionObjectPtr, rot: &[f32; 3]) {
    if obj.is_null() {
        return;
    }
    let mb = METHOD_NODE3D_SET_ROTATION.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [rot.as_ptr() as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut rot_var = VariantBuffer::zeroed();
    variant_from_vector3(rot_var.data.as_mut_ptr() as *mut c_void, *rot);
    let args = [rot_var.data.as_ptr() as *const c_void];
    call_object_method_void(obj, "set_rotation", &args);
}

pub unsafe fn node3d_get_rotation_degrees(obj: GDExtensionObjectPtr) -> [f32; 3] {
    if obj.is_null() {
        return [0.0; 3];
    }
    let mb = METHOD_NODE3D_GET_ROTATION_DEGREES.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut rot = [0.0f32; 3];
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), rot.as_mut_ptr() as *mut c_void);
        return rot;
    }
    call_object_method_ret_vector3(obj, "get_rotation_degrees")
}

pub unsafe fn node3d_set_rotation_degrees(obj: GDExtensionObjectPtr, rot: &[f32; 3]) {
    if obj.is_null() {
        return;
    }
    let mb = METHOD_NODE3D_SET_ROTATION_DEGREES.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [rot.as_ptr() as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut rot_var = VariantBuffer::zeroed();
    variant_from_vector3(rot_var.data.as_mut_ptr() as *mut c_void, *rot);
    let args = [rot_var.data.as_ptr() as *const c_void];
    call_object_method_void(obj, "set_rotation_degrees", &args);
}

#[inline]
pub unsafe fn node3d_get_rotation_degrees_y(obj: GDExtensionObjectPtr) -> f32 {
    node3d_get_rotation_degrees(obj)[1]
}

#[inline]
pub unsafe fn node_get_parent(node_obj: GDExtensionObjectPtr) -> GDExtensionObjectPtr {
    if node_obj.is_null() {
        return std::ptr::null_mut();
    }
    let mb = METHOD_NODE_GET_PARENT.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret: GDExtensionObjectPtr = std::ptr::null_mut();
        ptrcall_fn(mb as *mut c_void, node_obj, std::ptr::null(), &mut ret as *mut GDExtensionObjectPtr as *mut c_void);
        return ret;
    }
    call_object_method_ret_obj(node_obj, "get_parent")
}

pub unsafe fn node_reparent(child_obj: GDExtensionObjectPtr, new_parent_obj: GDExtensionObjectPtr, keep_global_transform: bool) {
    if child_obj.is_null() || new_parent_obj.is_null() {
        return;
    }
    let cur_parent = node_get_parent(child_obj);
    if cur_parent == new_parent_obj {
        return;
    }
    let mb = METHOD_NODE_REPARENT.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let keep: u8 = if keep_global_transform { 1 } else { 0 };
        let args = [
            &new_parent_obj as *const GDExtensionObjectPtr as *const c_void,
            &keep as *const u8 as *const c_void,
        ];
        ptrcall_fn(mb as *mut c_void, child_obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut parent_var = VariantBuffer::zeroed();
    variant_from_object(parent_var.data.as_mut_ptr() as *mut c_void, new_parent_obj);
    let mut keep_var = VariantBuffer::zeroed();
    variant_from_bool(keep_var.data.as_mut_ptr() as *mut c_void, keep_global_transform);
    let args = [
        parent_var.data.as_ptr() as GDExtensionConstVariantPtr,
        keep_var.data.as_ptr() as GDExtensionConstVariantPtr,
    ];
    call_object_method_void(child_obj, "reparent", &args);
}

pub unsafe fn node_add_child_obj(parent_obj: GDExtensionObjectPtr, child_obj: GDExtensionObjectPtr) {
    if parent_obj.is_null() || child_obj.is_null() {
        return;
    }
    let mb = METHOD_NODE_ADD_CHILD.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let force_readable_name: u8 = 0;
        let internal: i64 = 0;
        let args = [
            &child_obj as *const GDExtensionObjectPtr as *const c_void,
            &force_readable_name as *const u8 as *const c_void,
            &internal as *const i64 as *const c_void,
        ];
        ptrcall_fn(mb as *mut c_void, parent_obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut child_var = VariantBuffer::zeroed();
    variant_from_object(child_var.data.as_mut_ptr() as *mut c_void, child_obj);
    let args = [child_var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(parent_obj, "add_child", &args);
}

pub unsafe fn node_remove_child_obj(parent_obj: GDExtensionObjectPtr, child_obj: GDExtensionObjectPtr) {
    if parent_obj.is_null() || child_obj.is_null() {
        return;
    }
    let mb = METHOD_NODE_REMOVE_CHILD.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let args = [&child_obj as *const GDExtensionObjectPtr as *const c_void];
        ptrcall_fn(mb as *mut c_void, parent_obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut child_var = VariantBuffer::zeroed();
    variant_from_object(child_var.data.as_mut_ptr() as *mut c_void, child_obj);
    let args = [child_var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(parent_obj, "remove_child", &args);
}

#[inline]
pub unsafe fn node_get_tree(node_obj: GDExtensionObjectPtr) -> GDExtensionObjectPtr {
    if node_obj.is_null() {
        return std::ptr::null_mut();
    }
    let mb = METHOD_NODE_GET_TREE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret: GDExtensionObjectPtr = std::ptr::null_mut();
        ptrcall_fn(mb as *mut c_void, node_obj, std::ptr::null(), &mut ret as *mut GDExtensionObjectPtr as *mut c_void);
        return ret;
    }
    call_object_method_ret_obj(node_obj, "get_tree")
}

#[inline]
pub unsafe fn scene_tree_get_current_scene(tree_obj: GDExtensionObjectPtr) -> GDExtensionObjectPtr {
    if tree_obj.is_null() {
        return std::ptr::null_mut();
    }
    let mb = METHOD_SCENE_TREE_GET_CURRENT_SCENE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret: GDExtensionObjectPtr = std::ptr::null_mut();
        ptrcall_fn(mb as *mut c_void, tree_obj, std::ptr::null(), &mut ret as *mut GDExtensionObjectPtr as *mut c_void);
        return ret;
    }
    call_object_method_ret_obj(tree_obj, "get_current_scene")
}

pub unsafe fn collision_shape3d_get_shape(col_obj: GDExtensionObjectPtr) -> GDExtensionObjectPtr {
    if col_obj.is_null() {
        return std::ptr::null_mut();
    }
    let mb = METHOD_COLLISION_SHAPE3D_GET_SHAPE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret_ref: GDExtensionObjectPtr = std::ptr::null_mut();
        ptrcall_fn(mb as *mut c_void, col_obj, std::ptr::null(), &mut ret_ref as *mut GDExtensionObjectPtr as *mut c_void);
        let shape_obj = ret_ref;
        if !ret_ref.is_null() {
            let ref_set_ptr = REF_SET_OBJECT.load(Ordering::Relaxed);
            if !ref_set_ptr.is_null() {
                let ref_set_fn: FnRefSetObject = std::mem::transmute(ref_set_ptr);
                ref_set_fn(&mut ret_ref as *mut GDExtensionObjectPtr as *mut c_void, std::ptr::null_mut());
            }
        }
        return shape_obj;
    }
    call_object_method_ret_obj(col_obj, "get_shape")
}

pub unsafe fn shape_set_radius(shape_obj: GDExtensionObjectPtr, radius: f32) {
    if shape_obj.is_null() {
        return;
    }
    let mut rad_var = VariantBuffer::zeroed();
    variant_from_float(rad_var.data.as_mut_ptr() as *mut c_void, radius as f64);
    let args = [rad_var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(shape_obj, "set_radius", &args);
}

pub unsafe fn shape_set_height(shape_obj: GDExtensionObjectPtr, height: f32) {
    if shape_obj.is_null() {
        return;
    }
    let mut h_var = VariantBuffer::zeroed();
    variant_from_float(h_var.data.as_mut_ptr() as *mut c_void, height as f64);
    let args = [h_var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(shape_obj, "set_height", &args);
}





static METHOD_BIND_HASH_OVERRIDES: RwLock<Option<&'static [(&'static str, &'static str, i64)]>> = RwLock::new(None);

/// Registers `MethodBind` hash overrides extracted from `extension_api.json` during `build.rs`.
pub fn set_method_bind_hash_overrides(overrides: &'static [(&'static str, &'static str, i64)]) {
    if let Ok(mut guard) = METHOD_BIND_HASH_OVERRIDES.write() {
        *guard = Some(overrides);
    }
}

unsafe fn load_method_bind(
    get_mb_fn: FnClassdbGetMethodBind,
    class_name: &str,
    class_sn: GDExtensionConstStringNamePtr,
    method_name: &str,
    default_hash: i64,
    slot: &AtomicPtr<()>,
) {
    let mut hash = default_hash;
    if let Ok(guard) = METHOD_BIND_HASH_OVERRIDES.read() {
        if let Some(overrides) = *guard {
            for &(cls, m, h) in overrides {
                if cls == class_name && m == method_name {
                    hash = h;
                    break;
                }
            }
        }
    }
    let method_sn = get_cached_string_name(method_name);
    let mb = get_mb_fn(class_sn, method_sn, hash);
    if mb.is_null() {
        let msg = format!(
            "FATAL: ClassDB::get_method_bind({}.{}, hash={}) returned null! Update extension_api.json or method hashes.",
            class_name, method_name, hash
        );
        eprintln!("{}", msg);
        print_error(&msg, "init_node_method_binds", file!(), line!() as i32);
        panic!("{}", msg);
    }
    slot.store(mb as *mut (), Ordering::Release);
}

unsafe fn try_load_method_bind(
    get_mb_fn: FnClassdbGetMethodBind,
    class_name: &str,
    class_sn: GDExtensionConstStringNamePtr,
    method_name: &str,
    default_hash: i64,
    slot: &AtomicPtr<()>,
) {
    let mut hash = default_hash;
    if let Ok(guard) = METHOD_BIND_HASH_OVERRIDES.read() {
        if let Some(overrides) = *guard {
            for &(cls, m, h) in overrides {
                if cls == class_name && m == method_name {
                    hash = h;
                    break;
                }
            }
        }
    }
    let method_sn = get_cached_string_name(method_name);
    let mb = get_mb_fn(class_sn, method_sn, hash);
    if !mb.is_null() {
        slot.store(mb as *mut (), Ordering::Release);
    }
}

pub unsafe fn node3d_is_visible_in_tree(obj: GDExtensionObjectPtr) -> bool {
    if obj.is_null() {
        return false;
    }
    let mb = METHOD_NODE3D_IS_VISIBLE_IN_TREE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret: u8 = 0;
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), &mut ret as *mut u8 as *mut c_void);
        return ret != 0;
    }
    call_object_method_ret_bool(obj, "is_visible_in_tree")
}

pub unsafe fn node3d_is_visible(obj: GDExtensionObjectPtr) -> bool {
    if obj.is_null() {
        return false;
    }
    let mb = METHOD_NODE3D_IS_VISIBLE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret: u8 = 0;
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), &mut ret as *mut u8 as *mut c_void);
        return ret != 0;
    }
    call_object_method_ret_bool(obj, "is_visible")
}

pub unsafe fn node3d_set_visible(obj: GDExtensionObjectPtr, visible: bool) {
    if obj.is_null() {
        return;
    }
    let mb = METHOD_NODE3D_SET_VISIBLE.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let val: u8 = if visible { 1 } else { 0 };
        let args = [&val as *const u8 as *const c_void];
        ptrcall_fn(mb as *mut c_void, obj, args.as_ptr(), std::ptr::null_mut());
        return;
    }
    let mut var = VariantBuffer::zeroed();
    variant_from_bool(var.data.as_mut_ptr() as *mut c_void, visible);
    let args = [var.data.as_ptr() as GDExtensionConstVariantPtr];
    call_object_method_void(obj, "set_visible", &args);
}

pub unsafe fn rigidbody3d_is_sleeping(obj: GDExtensionObjectPtr) -> bool {
    if obj.is_null() {
        return false;
    }
    let mb = METHOD_RIGIDBODY_IS_SLEEPING.load(Ordering::Relaxed);
    let ptrcall = OBJECT_METHOD_BIND_PTRCALL.load(Ordering::Relaxed);
    if !mb.is_null() && !ptrcall.is_null() {
        let ptrcall_fn: FnObjectMethodBindPtrcall = std::mem::transmute(ptrcall);
        let mut ret: u8 = 0;
        ptrcall_fn(mb as *mut c_void, obj, std::ptr::null(), &mut ret as *mut u8 as *mut c_void);
        return ret != 0;
    }
    call_object_method_ret_bool(obj, "is_sleeping")
}

unsafe fn init_node_method_binds() {
    let get_method_bind_ptr = CLASSDB_GET_METHOD_BIND.load(Ordering::Relaxed);
    if get_method_bind_ptr.is_null() {
        let msg = "FATAL: classdb_get_method_bind function pointer is null!";
        eprintln!("{}", msg);
        panic!("{}", msg);
    }
    let get_mb_fn: FnClassdbGetMethodBind = std::mem::transmute(get_method_bind_ptr);

    let engine_sn = get_cached_string_name("Engine");
    let obj_sn = get_cached_string_name("Object");
    let node_sn = get_cached_string_name("Node");
    let tree_sn = get_cached_string_name("SceneTree");
    let col_shape_sn = get_cached_string_name("CollisionShape3D");
    let col_obj_sn = get_cached_string_name("CollisionObject3D");
    let rb_sn = get_cached_string_name("RigidBody3D");
    let n3d_sn = get_cached_string_name("Node3D");
    let state_sn = get_cached_string_name("PhysicsDirectBodyState3D");

    let specs: &[(&str, GDExtensionConstStringNamePtr, &str, i64, &AtomicPtr<()>)] = &[
        ("Engine", engine_sn, "is_editor_hint", 36873697, &METHOD_ENGINE_IS_EDITOR_HINT),
        ("Engine", engine_sn, "get_physics_frames", 3905245786, &METHOD_ENGINE_GET_PHYSICS_FRAMES),

        ("Object", obj_sn, "is_class", 2619796661, &METHOD_OBJECT_IS_CLASS),

        ("Node", node_sn, "set_process", 2586408642, &METHOD_SET_PROCESS),
        ("Node", node_sn, "set_physics_process", 2586408642, &METHOD_SET_PHYSICS_PROCESS),
        ("Node", node_sn, "get_process_delta_time", 1740695150, &METHOD_GET_PROCESS_DELTA),
        ("Node", node_sn, "get_physics_process_delta_time", 1740695150, &METHOD_GET_PHYSICS_PROCESS_DELTA),
        ("Node", node_sn, "is_inside_tree", 36873697, &METHOD_NODE_IS_INSIDE_TREE),
        ("Node", node_sn, "get_parent", 3160264692, &METHOD_NODE_GET_PARENT),
        ("Node", node_sn, "get_owner", 3160264692, &METHOD_NODE_GET_OWNER),
        ("Node", node_sn, "set_owner", 1078189570, &METHOD_NODE_SET_OWNER),
        ("Node", node_sn, "move_child", 3315886247, &METHOD_NODE_MOVE_CHILD),
        ("Node", node_sn, "get_index", 894402480, &METHOD_NODE_GET_INDEX),
        ("Node", node_sn, "set_process_mode", 1841290486, &METHOD_NODE_SET_PROCESS_MODE),
        ("Node", node_sn, "queue_free", 3218959716, &METHOD_NODE_QUEUE_FREE),
        ("Node", node_sn, "add_child", 3863233950, &METHOD_NODE_ADD_CHILD),
        ("Node", node_sn, "remove_child", 1078189570, &METHOD_NODE_REMOVE_CHILD),
        ("Node", node_sn, "reparent", 3685795103, &METHOD_NODE_REPARENT),
        ("Node", node_sn, "get_tree", 2958820483, &METHOD_NODE_GET_TREE),
        ("Node", node_sn, "get_child_count", 894402480, &METHOD_NODE_GET_CHILD_COUNT),
        ("Node", node_sn, "get_child", 541253412, &METHOD_NODE_GET_CHILD),

        ("SceneTree", tree_sn, "get_current_scene", 3160264692, &METHOD_SCENE_TREE_GET_CURRENT_SCENE),

        ("CollisionShape3D", col_shape_sn, "get_shape", 3214262478, &METHOD_COLLISION_SHAPE3D_GET_SHAPE),
        ("CollisionObject3D", col_obj_sn, "shape_find_owner", 923996154, &METHOD_COLLISION_OBJECT_SHAPE_FIND_OWNER),
        ("CollisionObject3D", col_obj_sn, "shape_owner_get_owner", 3332903315, &METHOD_COLLISION_OBJECT_SHAPE_OWNER_GET_OWNER),

        ("RigidBody3D", rb_sn, "set_center_of_mass_mode", 3625866032, &METHOD_SET_CENTER_OF_MASS_MODE),
        ("RigidBody3D", rb_sn, "set_gravity_scale", 373806689, &METHOD_SET_GRAVITY_SCALE),
        ("RigidBody3D", rb_sn, "get_gravity_scale", 1740695150, &METHOD_GET_GRAVITY_SCALE),
        ("RigidBody3D", rb_sn, "set_freeze_enabled", 2586408642, &METHOD_SET_FREEZE_ENABLED),
        ("RigidBody3D", rb_sn, "set_freeze_mode", 1319914653, &METHOD_SET_FREEZE_MODE),
        ("RigidBody3D", rb_sn, "set_linear_velocity", 3460891852, &METHOD_SET_LINEAR_VELOCITY),
        ("RigidBody3D", rb_sn, "get_linear_velocity", 3360562783, &METHOD_GET_LINEAR_VELOCITY),
        ("RigidBody3D", rb_sn, "set_angular_velocity", 3460891852, &METHOD_SET_ANGULAR_VELOCITY),
        ("RigidBody3D", rb_sn, "get_angular_velocity", 3360562783, &METHOD_GET_ANGULAR_VELOCITY),
        ("RigidBody3D", rb_sn, "set_use_custom_integrator", 2586408642, &METHOD_SET_USE_CUSTOM_INTEGRATOR),
        ("RigidBody3D", rb_sn, "is_using_custom_integrator", 2240911060, &METHOD_IS_USING_CUSTOM_INTEGRATOR),
        ("RigidBody3D", rb_sn, "is_lock_rotation_enabled", 36873697, &METHOD_IS_LOCK_ROTATION_ENABLED),
        ("RigidBody3D", rb_sn, "set_lock_rotation_enabled", 2586408642, &METHOD_SET_LOCK_ROTATION_ENABLED),
        ("RigidBody3D", rb_sn, "set_max_contacts_reported", 1286410249, &METHOD_SET_MAX_CONTACTS_REPORTED),
        ("RigidBody3D", rb_sn, "set_contact_monitor", 2586408642, &METHOD_SET_CONTACT_MONITOR),
        ("RigidBody3D", rb_sn, "set_mass", 373806689, &METHOD_SET_MASS),
        ("RigidBody3D", rb_sn, "get_mass", 1740695150, &METHOD_GET_MASS),
        ("RigidBody3D", rb_sn, "set_center_of_mass", 3460891852, &METHOD_SET_CENTER_OF_MASS),
        ("RigidBody3D", rb_sn, "get_center_of_mass", 3360562783, &METHOD_GET_CENTER_OF_MASS),
        ("RigidBody3D", rb_sn, "apply_central_impulse", 3460891852, &METHOD_RIGIDBODY_APPLY_CENTRAL_IMPULSE),
        ("RigidBody3D", rb_sn, "apply_torque_impulse", 3460891852, &METHOD_RIGIDBODY_APPLY_TORQUE_IMPULSE),

        ("Node3D", n3d_sn, "get_global_transform", 3229777777, &METHOD_NODE3D_GET_GLOBAL_TRANSFORM),
        ("Node3D", n3d_sn, "set_global_transform", 2952846383, &METHOD_NODE3D_SET_GLOBAL_TRANSFORM),
        ("Node3D", n3d_sn, "get_global_position", 3360562783, &METHOD_NODE3D_GET_GLOBAL_POSITION),
        ("Node3D", n3d_sn, "set_global_position", 3460891852, &METHOD_NODE3D_SET_GLOBAL_POSITION),
        ("Node3D", n3d_sn, "get_transform", 3229777777, &METHOD_NODE3D_GET_TRANSFORM),
        ("Node3D", n3d_sn, "set_transform", 2952846383, &METHOD_NODE3D_SET_TRANSFORM),
        ("Node3D", n3d_sn, "set_notify_transform", 2586408642, &METHOD_NODE3D_SET_NOTIFY_TRANSFORM),
        ("Node3D", n3d_sn, "get_rotation", 3360562783, &METHOD_NODE3D_GET_ROTATION),
        ("Node3D", n3d_sn, "set_rotation", 3460891852, &METHOD_NODE3D_SET_ROTATION),
        ("Node3D", n3d_sn, "get_rotation_degrees", 3360562783, &METHOD_NODE3D_GET_ROTATION_DEGREES),
        ("Node3D", n3d_sn, "set_rotation_degrees", 3460891852, &METHOD_NODE3D_SET_ROTATION_DEGREES),
        ("Node3D", n3d_sn, "set_scale", 3460891852, &METHOD_NODE3D_SET_SCALE),

        ("PhysicsDirectBodyState3D", state_sn, "get_contact_count", 3905245786, &METHOD_STATE_GET_CONTACT_COUNT),
        ("PhysicsDirectBodyState3D", state_sn, "get_contact_local_shape", 923996154, &METHOD_STATE_GET_CONTACT_LOCAL_SHAPE),
        ("PhysicsDirectBodyState3D", state_sn, "get_contact_impulse", 711720468, &METHOD_STATE_GET_CONTACT_IMPULSE),
        ("PhysicsDirectBodyState3D", state_sn, "get_contact_local_normal", 711720468, &METHOD_STATE_GET_CONTACT_LOCAL_NORMAL),
        ("PhysicsDirectBodyState3D", state_sn, "get_contact_local_position", 711720468, &METHOD_STATE_GET_CONTACT_LOCAL_POSITION),
        ("PhysicsDirectBodyState3D", state_sn, "get_contact_collider_position", 711720468, &METHOD_STATE_GET_CONTACT_COLLIDER_POSITION),
        ("PhysicsDirectBodyState3D", state_sn, "get_contact_collider_velocity_at_position", 711720468, &METHOD_STATE_GET_CONTACT_COLLIDER_VELOCITY),
        ("PhysicsDirectBodyState3D", state_sn, "get_contact_collider_object", 3332903315, &METHOD_STATE_GET_CONTACT_COLLIDER_OBJECT),
        ("PhysicsDirectBodyState3D", state_sn, "get_linear_velocity", 3360562783, &METHOD_STATE_GET_LINEAR_VELOCITY),
        ("PhysicsDirectBodyState3D", state_sn, "set_linear_velocity", 3460891852, &METHOD_STATE_SET_LINEAR_VELOCITY),
        ("PhysicsDirectBodyState3D", state_sn, "get_angular_velocity", 3360562783, &METHOD_STATE_GET_ANGULAR_VELOCITY),
        ("PhysicsDirectBodyState3D", state_sn, "set_angular_velocity", 3460891852, &METHOD_STATE_SET_ANGULAR_VELOCITY),
        ("PhysicsDirectBodyState3D", state_sn, "get_transform", 3229777777, &METHOD_STATE_GET_TRANSFORM),
        ("PhysicsDirectBodyState3D", state_sn, "set_transform", 2952846383, &METHOD_STATE_SET_TRANSFORM),
        ("PhysicsDirectBodyState3D", state_sn, "get_total_gravity", 3360562783, &METHOD_STATE_GET_TOTAL_GRAVITY),
        ("PhysicsDirectBodyState3D", state_sn, "apply_central_impulse", 2007698547, &METHOD_STATE_APPLY_CENTRAL_IMPULSE),
        ("PhysicsDirectBodyState3D", state_sn, "apply_central_force", 2007698547, &METHOD_STATE_APPLY_CENTRAL_FORCE),
        ("PhysicsDirectBodyState3D", state_sn, "apply_torque", 3460891852, &METHOD_STATE_APPLY_TORQUE),
        ("PhysicsDirectBodyState3D", state_sn, "get_inverse_mass", 1740695150, &METHOD_STATE_GET_INVERSE_MASS),
        ("PhysicsDirectBodyState3D", state_sn, "get_inverse_inertia_tensor", 2716978435, &METHOD_STATE_GET_INVERSE_INERTIA_TENSOR),
        ("PhysicsDirectBodyState3D", state_sn, "get_step", 1740695150, &METHOD_STATE_GET_STEP),
    ];

    for &(cls, cls_sn, method, hash, slot) in specs {
        load_method_bind(get_mb_fn, cls, cls_sn, method, hash, slot);
    }

    // Optional fast-path binds (never panic if hash/class differs — fallback uses variant_call)
    try_load_method_bind(get_mb_fn, "Node3D", n3d_sn, "is_visible_in_tree", 36873697, &METHOD_NODE3D_IS_VISIBLE_IN_TREE);
    try_load_method_bind(get_mb_fn, "Node3D", n3d_sn, "is_visible", 36873697, &METHOD_NODE3D_IS_VISIBLE);
    try_load_method_bind(get_mb_fn, "Node3D", n3d_sn, "set_visible", 2586408642, &METHOD_NODE3D_SET_VISIBLE);
    try_load_method_bind(get_mb_fn, "RigidBody3D", rb_sn, "is_sleeping", 36873697, &METHOD_RIGIDBODY_IS_SLEEPING);

    let engine = global_get_singleton("Engine");
    if !engine.is_null() {
        ENGINE_SINGLETON.store(engine, Ordering::Release);
        CACHED_IS_EDITOR_HINT.store(0, Ordering::Release);
        let _ = engine_is_editor_hint();
    }
}

pub type GDExtensionClassCallVirtual = unsafe extern "C" fn(
    instance: GDExtensionClassInstancePtr,
    args: *const *const c_void,
    ret: *mut c_void,
);
pub type VirtualMethodResolver = fn(class_name: &'static str, method_name: &str) -> Option<GDExtensionClassCallVirtual>;

static EMPTY_VIRTUAL_RESOLVERS: [VirtualMethodResolver; 0] = [];
static VIRTUAL_RESOLVERS_WRITER: Mutex<Vec<VirtualMethodResolver>> = Mutex::new(Vec::new());
static VIRTUAL_RESOLVERS_PTR: AtomicPtr<VirtualMethodResolver> =
    AtomicPtr::new(EMPTY_VIRTUAL_RESOLVERS.as_ptr() as *mut VirtualMethodResolver);
static VIRTUAL_RESOLVERS_LEN: std::sync::atomic::AtomicUsize =
    std::sync::atomic::AtomicUsize::new(0);

pub fn register_virtual_resolver(resolver: VirtualMethodResolver) {
    unsafe {
        push_snapshot_item(
            &VIRTUAL_RESOLVERS_WRITER,
            &VIRTUAL_RESOLVERS_PTR,
            &VIRTUAL_RESOLVERS_LEN,
            None,
            resolver,
        );
    }
}

pub unsafe extern "C" fn rust_class_get_virtual(
    class_userdata: *mut c_void,
    name: GDExtensionConstStringNamePtr,
    _hash: u32,
) -> *mut c_void {
    if class_userdata.is_null() || name.is_null() {
        return std::ptr::null_mut();
    }
    let desc = &*(class_userdata as *const RustClassDescriptor);
    let method_name = string_name_to_string(name);

    for &resolver in desc.virtual_chain {
        if let Some(call_v) = resolver(&method_name) {
            return call_v as *mut c_void;
        }
    }

    for &resolver in load_snapshot_slice(&VIRTUAL_RESOLVERS_PTR, &VIRTUAL_RESOLVERS_LEN) {
        if let Some(call_v) = resolver(desc.name, &method_name) {
            return call_v as *mut c_void;
        }
    }
    std::ptr::null_mut()
}

pub unsafe fn make_class(
    library: GDExtensionClassLibraryPtr,
    name: &'static str,
    parent: &'static str,
    base: &'static str,
) -> usize {
    let reg_class_ptr = CLASSDB_REGISTER_CLASS6.load(Ordering::Relaxed);
    if reg_class_ptr.is_null() {
        return 0;
    }
    let reg_class_fn: FnClassdbRegisterExtensionClass6 = std::mem::transmute(reg_class_ptr);

    let class_sn = ManagedStringName::new(name).into_raw();
    let parent_sn = ManagedStringName::new(parent).into_raw();
    let base_sn = ManagedStringName::new(base).into_raw();

    let parents_snapshot = if let Ok(mut parents) = CLASS_PARENTS.lock() {
        parents.insert(name, parent);
        let snap = parents.clone();
        let leaked: &'static FxHashMap<&'static str, &'static str> = Box::leak(Box::new(snap.clone()));
        CLASS_PARENTS_SNAPSHOT.store(leaked as *const _ as *mut _, Ordering::Release);
        snap
    } else {
        FxHashMap::default()
    };

    let mut notif_vec_rev: Vec<fn(&RustNodeInstance, i32)> = Vec::new();
    let mut prop_set_vec: Vec<fn(&RustNodeInstance, usize, GDExtensionConstVariantPtr) -> bool> = Vec::new();
    let mut virtual_vec: Vec<fn(&str) -> Option<GDExtensionClassCallVirtual>> = Vec::new();
    let mut factory = None;
    let mut is_modern_class = false;

    if let Ok(handlers) = CLASS_HANDLERS.lock() {
        if let Some(own_h) = handlers.get(name) {
            is_modern_class = true;
            factory = Some(own_h.factory);
        }
        let mut cur = name;
        let mut depth = 0;
        loop {
            if let Some(h) = handlers.get(cur) {
                if let Some(cb) = h.on_notification {
                    notif_vec_rev.push(cb);
                }
                if let Some(cb) = h.on_property_set {
                    prop_set_vec.push(cb);
                }
                virtual_vec.push(h.resolve_virtual);
            }
            match parents_snapshot.get(cur) {
                Some(&p) => {
                    cur = p;
                    depth += 1;
                    if depth > 32 {
                        break;
                    }
                }
                None => break,
            }
        }
    }

    let notif_fwd: &'static [fn(&RustNodeInstance, i32)] = if notif_vec_rev.is_empty() {
        &[]
    } else {
        Box::leak(notif_vec_rev.iter().copied().rev().collect::<Vec<_>>().into_boxed_slice())
    };
    let notif_rev: &'static [fn(&RustNodeInstance, i32)] = if notif_vec_rev.is_empty() {
        &[]
    } else {
        Box::leak(notif_vec_rev.into_boxed_slice())
    };
    let prop_set_chain: &'static [fn(&RustNodeInstance, usize, GDExtensionConstVariantPtr) -> bool] = if prop_set_vec.is_empty() {
        &[]
    } else {
        Box::leak(prop_set_vec.into_boxed_slice())
    };
    let virtual_chain: &'static [fn(&str) -> Option<GDExtensionClassCallVirtual>] = if virtual_vec.is_empty() {
        &[]
    } else {
        Box::leak(virtual_vec.into_boxed_slice())
    };

    let desc = Box::leak(Box::new(RustClassDescriptor {
        name,
        parent,
        base_godot_class: base,
        class_sn,
        parent_sn,
        base_sn,
        notif_fwd,
        notif_rev,
        prop_set_chain,
        virtual_chain,
        factory,
    }));

    let use_notifications = !notif_fwd.is_empty() || HAS_NOTIFICATION_HOOKS.load(Ordering::Relaxed) || !is_modern_class;
    let use_set = !prop_set_chain.is_empty() || HAS_PROPERTY_SET_HOOKS.load(Ordering::Relaxed) || !is_modern_class;
    let use_get = HAS_PROPERTY_GET_HOOKS.load(Ordering::Relaxed) || !is_modern_class;

    let info = GDExtensionClassCreationInfo6 {
        is_virtual: 0,
        is_abstract: 0,
        is_exposed: 1,
        is_runtime: 0,
        icon_path: std::ptr::null(),
        set_func: if use_set { Some(rust_class_set) } else { None },
        get_func: if use_get { Some(rust_class_get) } else { None },
        get_property_list_func: None,
        free_property_list_func: None,
        property_can_revert_func: None,
        property_get_revert_func: None,
        validate_property_func: None,
        notification_func: if use_notifications { Some(rust_class_notification) } else { None },
        to_string_func: None,
        reference_func: None,
        unreference_func: None,
        create_instance_func: Some(rust_create_instance),
        free_instance_func: Some(rust_free_instance),
        recreate_instance_func: Some(rust_recreate_instance),
        get_virtual_func: Some(rust_class_get_virtual),
        get_virtual_call_data_func: None,
        call_virtual_with_data_func: None,
        class_userdata: desc as *mut _ as *mut c_void,
    };

    reg_class_fn(
        library,
        &desc.class_sn as *const _ as *const c_void,
        &desc.parent_sn as *const _ as *const c_void,
        &info,
    );

    if let Ok(mut classes) = REGISTERED_CLASSES.lock() {
        classes.push(class_sn);
    }

    class_sn
}

pub type GameInitCallback = unsafe fn(GDExtensionClassLibraryPtr);
static GAME_INIT_CALLBACK: std::sync::atomic::AtomicPtr<()> = std::sync::atomic::AtomicPtr::new(std::ptr::null_mut());

pub fn set_game_init_callback(cb: GameInitCallback) {
    GAME_INIT_CALLBACK.store(cb as *mut (), std::sync::atomic::Ordering::Release);
}

pub fn get_game_init_callback() -> Option<GameInitCallback> {
    let ptr = GAME_INIT_CALLBACK.load(std::sync::atomic::Ordering::Relaxed);
    if ptr.is_null() {
        None
    } else {
        unsafe { Some(std::mem::transmute::<*mut (), GameInitCallback>(ptr)) }
    }
}

unsafe extern "C" fn rust_extension_initialize(
    userdata: *mut c_void,
    level: GDExtensionInitializationLevel,
) {
    if level == GDExtensionInitializationLevel::Scene {
        // Initialize all Godot MethodBinds before registering user classes so
        // class registration and default instance construction can safely use ptrcalls.
        init_node_method_binds();
        let library = userdata as GDExtensionClassLibraryPtr;
        if let Some(cb) = get_game_init_callback() {
            cb(library);
        }
    } else if level == GDExtensionInitializationLevel::Editor {
        load_registered_editor_help();
    }
}

unsafe extern "C" fn rust_extension_deinitialize(
    userdata: *mut c_void,
    level: GDExtensionInitializationLevel,
) {
    if level == GDExtensionInitializationLevel::Scene {
        let library = userdata as GDExtensionClassLibraryPtr;
        let unreg_ptr = CLASSDB_UNREGISTER_CLASS.load(Ordering::Relaxed);
        if !library.is_null() && !unreg_ptr.is_null() {
            let unreg_fn: FnClassdbUnregisterExtensionClass = std::mem::transmute(unreg_ptr);
            if let Ok(mut classes) = REGISTERED_CLASSES.lock() {
                // Unregister in reverse registration order so derived classes are removed
                // before their parent classes (required by Godot's GDExtension::_unregister_extension_class).
                while let Some(class_sn) = classes.pop() {
                    unreg_fn(library, &class_sn as *const usize as GDExtensionConstStringNamePtr);
                }
            }
        }
        EDITOR_DOCS_LOADED.store(false, Ordering::Release);
    }
}

pub unsafe extern "C" fn gdextension_entry(
    p_get_proc_address: GDExtensionInterfaceGetProcAddress,
    p_library: GDExtensionClassLibraryPtr,
    r_initialization: *mut GDExtensionInitialization,
) -> GDExtensionBool {
    std::panic::set_hook(Box::new(|info| {
        eprintln!("==================================================");
        eprintln!("RUST PANIC: {}", info);
        eprintln!("==================================================");
    }));
    if p_get_proc_address.is_none() || r_initialization.is_null() {
        return 0;
    }
    let get_proc = p_get_proc_address.unwrap();
    GET_PROC_ADDRESS.store(get_proc as *mut (), Ordering::Release);
    LIBRARY_TOKEN.store(p_library as *mut (), Ordering::Release);

    let get_symbol = |name: &str| -> *mut c_void {
        if let Ok(c_str) = std::ffi::CString::new(name) {
            get_proc(c_str.as_ptr())
        } else {
            std::ptr::null_mut()
        }
    };

    STRING_NAME_NEW.store(get_symbol("string_name_new_with_utf8_chars") as *mut (), Ordering::Release);
    STRING_NAME_NEW_AND_LEN.store(get_symbol("string_name_new_with_utf8_chars_and_len") as *mut (), Ordering::Release);
    STRING_NEW_WITH_UTF8_CHARS.store(get_symbol("string_new_with_utf8_chars") as *mut (), Ordering::Release);
    STRING_NEW_WITH_UTF8_CHARS_AND_LEN.store(get_symbol("string_new_with_utf8_chars_and_len") as *mut (), Ordering::Release);
    CLASSDB_REGISTER_CLASS6.store(get_symbol("classdb_register_extension_class6") as *mut (), Ordering::Release);
    CLASSDB_UNREGISTER_CLASS.store(get_symbol("classdb_unregister_extension_class") as *mut (), Ordering::Release);
    CLASSDB_REGISTER_METHOD.store(get_symbol("classdb_register_extension_class_method") as *mut (), Ordering::Release);
    CLASSDB_REGISTER_PROPERTY.store(get_symbol("classdb_register_extension_class_property") as *mut (), Ordering::Release);
    CLASSDB_REGISTER_PROPERTY_GROUP.store(get_symbol("classdb_register_extension_class_property_group") as *mut (), Ordering::Release);
    CLASSDB_REGISTER_PROPERTY_SUBGROUP.store(get_symbol("classdb_register_extension_class_property_subgroup") as *mut (), Ordering::Release);
    CLASSDB_REGISTER_SIGNAL.store(get_symbol("classdb_register_extension_class_signal") as *mut (), Ordering::Release);
    CLASSDB_REGISTER_INTEGER_CONSTANT.store(get_symbol("classdb_register_extension_class_integer_constant") as *mut (), Ordering::Release);
    CLASSDB_CONSTRUCT_OBJECT.store(get_symbol("classdb_construct_object") as *mut (), Ordering::Release);
    GLOBAL_GET_SINGLETON.store(get_symbol("global_get_singleton") as *mut (), Ordering::Release);
    OBJECT_SET_INSTANCE.store(get_symbol("object_set_instance") as *mut (), Ordering::Release);
    OBJECT_SET_INSTANCE_BINDING.store(get_symbol("object_set_instance_binding") as *mut (), Ordering::Release);
    OBJECT_GET_INSTANCE_BINDING.store(get_symbol("object_get_instance_binding") as *mut (), Ordering::Release);
    OBJECT_FREE_INSTANCE_BINDING.store(get_symbol("object_free_instance_binding") as *mut (), Ordering::Release);
    REF_SET_OBJECT.store(get_symbol("ref_set_object") as *mut (), Ordering::Release);
    VARIANT_NEW_COPY.store(get_symbol("variant_new_copy") as *mut (), Ordering::Release);
    VARIANT_DESTROY.store(get_symbol("variant_destroy") as *mut (), Ordering::Release);
    VARIANT_NEW_NIL.store(get_symbol("variant_new_nil") as *mut (), Ordering::Release);
    VARIANT_CONSTRUCT.store(get_symbol("variant_construct") as *mut (), Ordering::Release);

    let get_from_sym = get_symbol("get_variant_from_type_constructor");
    GET_FROM_TYPE_CTOR.store(get_from_sym as *mut (), Ordering::Release);
    let get_to_sym = get_symbol("get_variant_to_type_constructor");
    GET_TO_TYPE_CTOR.store(get_to_sym as *mut (), Ordering::Release);

    OBJECT_GET_ID.store(get_symbol("object_get_instance_id") as *mut (), Ordering::Release);
    OBJECT_GET_FROM_ID.store(get_symbol("object_get_instance_from_id") as *mut (), Ordering::Release);
    OBJECT_HAS_SCRIPT_METHOD.store(get_symbol("object_has_script_method") as *mut (), Ordering::Release);
    OBJECT_CALL_SCRIPT_METHOD.store(get_symbol("object_call_script_method") as *mut (), Ordering::Release);
    CLASSDB_REGISTER_VIRTUAL_METHOD.store(get_symbol("classdb_register_extension_class_virtual_method") as *mut (), Ordering::Release);
    CLASSDB_GET_METHOD_BIND.store(get_symbol("classdb_get_method_bind") as *mut (), Ordering::Release);
    OBJECT_METHOD_BIND_PTRCALL.store(get_symbol("object_method_bind_ptrcall") as *mut (), Ordering::Release);
    VARIANT_CALL.store(get_symbol("variant_call") as *mut (), Ordering::Release);
    VARIANT_GET_NAMED.store(get_symbol("variant_get_named") as *mut (), Ordering::Release);
    VARIANT_GET_TYPE.store(get_symbol("variant_get_type") as *mut (), Ordering::Release);
    VARIANT_STRINGIFY.store(get_symbol("variant_stringify") as *mut (), Ordering::Release);
    STRING_TO_UTF8_CHARS.store(get_symbol("string_to_utf8_chars") as *mut (), Ordering::Release);

    let destr_sym = get_symbol("variant_get_ptr_destructor");
    if !destr_sym.is_null() {
        VARIANT_GET_PTR_DESTRUCTOR.store(destr_sym as *mut (), Ordering::Release);
        let destr_fn: FnVariantGetPtrDestructor = std::mem::transmute(destr_sym);
        for vtype in 1..GDEXTENSION_VARIANT_TYPE_MAX {
            PTR_DESTRUCTORS[vtype] = destr_fn(vtype as u32);
        }
        if let Some(str_destr) = PTR_DESTRUCTORS[GDEXTENSION_VARIANT_TYPE_STRING as usize] {
            STRING_DESTRUCTOR.store(str_destr as *mut (), Ordering::Release);
        }
        if let Some(sn_destr) = PTR_DESTRUCTORS[GDEXTENSION_VARIANT_TYPE_STRING_NAME as usize] {
            STRING_NAME_DESTRUCTOR.store(sn_destr as *mut (), Ordering::Release);
        }
    }

    if !get_from_sym.is_null() {
        let get_from_fn: FnGetVariantFromTypeConstructor = std::mem::transmute(get_from_sym);
        for vtype in 1..GDEXTENSION_VARIANT_TYPE_MAX {
            FROM_TYPE_CTORS[vtype] = get_from_fn(vtype as u32);
        }
    }
    if !get_to_sym.is_null() {
        let get_to_fn: FnGetVariantToTypeConstructor = std::mem::transmute(get_to_sym);
        for vtype in 1..GDEXTENSION_VARIANT_TYPE_MAX {
            TO_TYPE_CTORS[vtype] = get_to_fn(vtype as u32);
        }
    }
    TYPE_TABLES_READY.store(true, Ordering::Release);

    let get_internal_sym = get_symbol("variant_get_ptr_internal_getter");
    if !get_internal_sym.is_null() {
        let get_internal_fn: FnVariantGetInternalPtrFunc = std::mem::transmute(get_internal_sym);
        if let Some(dict_ptr_fn) = get_internal_fn(GDEXTENSION_VARIANT_TYPE_DICTIONARY) {
            DICTIONARY_GET_INTERNAL_PTR.store(dict_ptr_fn as *mut (), Ordering::Release);
        }
        if let Some(f) = get_internal_fn(GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY) {
            PACKED_BYTE_GET_INTERNAL_PTR.store(f as *mut (), Ordering::Release);
        }
        if let Some(f) = get_internal_fn(GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY) {
            PACKED_INT32_GET_INTERNAL_PTR.store(f as *mut (), Ordering::Release);
        }
        if let Some(f) = get_internal_fn(GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT32_ARRAY) {
            PACKED_FLOAT32_GET_INTERNAL_PTR.store(f as *mut (), Ordering::Release);
        }
        if let Some(f) = get_internal_fn(GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR2_ARRAY) {
            PACKED_VECTOR2_GET_INTERNAL_PTR.store(f as *mut (), Ordering::Release);
        }
        if let Some(f) = get_internal_fn(GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR3_ARRAY) {
            PACKED_VECTOR3_GET_INTERNAL_PTR.store(f as *mut (), Ordering::Release);
        }
    }

    PACKED_BYTE_OPERATOR_INDEX.store(get_symbol("packed_byte_array_operator_index") as *mut (), Ordering::Release);
    PACKED_INT32_OPERATOR_INDEX.store(get_symbol("packed_int32_array_operator_index") as *mut (), Ordering::Release);
    PACKED_FLOAT32_OPERATOR_INDEX.store(get_symbol("packed_float32_array_operator_index") as *mut (), Ordering::Release);
    PACKED_VECTOR2_OPERATOR_INDEX.store(get_symbol("packed_vector2_array_operator_index") as *mut (), Ordering::Release);
    PACKED_VECTOR3_OPERATOR_INDEX.store(get_symbol("packed_vector3_array_operator_index") as *mut (), Ordering::Release);
    PACKED_BYTE_OPERATOR_INDEX_CONST.store(get_symbol("packed_byte_array_operator_index_const") as *mut (), Ordering::Release);
    PACKED_INT32_OPERATOR_INDEX_CONST.store(get_symbol("packed_int32_array_operator_index_const") as *mut (), Ordering::Release);
    PACKED_FLOAT32_OPERATOR_INDEX_CONST.store(get_symbol("packed_float32_array_operator_index_const") as *mut (), Ordering::Release);
    PACKED_VECTOR2_OPERATOR_INDEX_CONST.store(get_symbol("packed_vector2_array_operator_index_const") as *mut (), Ordering::Release);
    PACKED_VECTOR3_OPERATOR_INDEX_CONST.store(get_symbol("packed_vector3_array_operator_index_const") as *mut (), Ordering::Release);

    let get_builtin_sym = get_symbol("variant_get_ptr_builtin_method");
    if !get_builtin_sym.is_null() {
        let get_builtin_fn: FnVariantGetPtrBuiltinMethod = std::mem::transmute(get_builtin_sym);
        let size_sn = ManagedStringName::new("size");
        const PACKED_SIZE_HASH: GDExtensionInt = 3173160232;
        if let Some(f) = get_builtin_fn(GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY, size_sn.as_ptr(), PACKED_SIZE_HASH) {
            PACKED_BYTE_SIZE_METHOD.store(f as *mut (), Ordering::Release);
        }
        if let Some(f) = get_builtin_fn(GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY, size_sn.as_ptr(), PACKED_SIZE_HASH) {
            PACKED_INT32_SIZE_METHOD.store(f as *mut (), Ordering::Release);
        }
        if let Some(f) = get_builtin_fn(GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT32_ARRAY, size_sn.as_ptr(), PACKED_SIZE_HASH) {
            PACKED_FLOAT32_SIZE_METHOD.store(f as *mut (), Ordering::Release);
        }
        if let Some(f) = get_builtin_fn(GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR2_ARRAY, size_sn.as_ptr(), PACKED_SIZE_HASH) {
            PACKED_VECTOR2_SIZE_METHOD.store(f as *mut (), Ordering::Release);
        }
        if let Some(f) = get_builtin_fn(GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR3_ARRAY, size_sn.as_ptr(), PACKED_SIZE_HASH) {
            PACKED_VECTOR3_SIZE_METHOD.store(f as *mut (), Ordering::Release);
        }

        let resize_sn = ManagedStringName::new("resize");
        const PACKED_RESIZE_HASH: GDExtensionInt = 848867239;
        if let Some(f) = get_builtin_fn(GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY, resize_sn.as_ptr(), PACKED_RESIZE_HASH) {
            PACKED_BYTE_RESIZE_METHOD.store(f as *mut (), Ordering::Release);
        }
        if let Some(f) = get_builtin_fn(GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY, resize_sn.as_ptr(), PACKED_RESIZE_HASH) {
            PACKED_INT32_RESIZE_METHOD.store(f as *mut (), Ordering::Release);
        }
        if let Some(f) = get_builtin_fn(GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT32_ARRAY, resize_sn.as_ptr(), PACKED_RESIZE_HASH) {
            PACKED_FLOAT32_RESIZE_METHOD.store(f as *mut (), Ordering::Release);
        }
        if let Some(f) = get_builtin_fn(GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR2_ARRAY, resize_sn.as_ptr(), PACKED_RESIZE_HASH) {
            PACKED_VECTOR2_RESIZE_METHOD.store(f as *mut (), Ordering::Release);
        }
        if let Some(f) = get_builtin_fn(GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR3_ARRAY, resize_sn.as_ptr(), PACKED_RESIZE_HASH) {
            PACKED_VECTOR3_RESIZE_METHOD.store(f as *mut (), Ordering::Release);
        }
    }

    EDITOR_HELP_LOAD_XML.store(get_symbol("editor_help_load_xml_from_utf8_chars") as *mut (), Ordering::Release);
    EDITOR_HELP_LOAD_XML_AND_LEN.store(get_symbol("editor_help_load_xml_from_utf8_chars_and_len") as *mut (), Ordering::Release);
    DICTIONARY_OPERATOR_INDEX.store(get_symbol("dictionary_operator_index") as *mut (), Ordering::Release);

    let init = &mut *r_initialization;
    init.minimum_initialization_level = GDExtensionInitializationLevel::Scene;
    init.userdata = p_library;
    init.initialize = Some(rust_extension_initialize);
    init.deinitialize = Some(rust_extension_deinitialize);

    1
}


pub struct GodotApiTable {
    pub print: unsafe extern "C" fn(*const u8),
    pub print_warning: unsafe extern "C" fn(*const u8, *const u8, *const u8, i32),
    pub print_error: unsafe extern "C" fn(*const u8, *const u8, *const u8, i32),
    pub node2d_create: unsafe extern "C" fn() -> u64,
    pub node_add_child: unsafe extern "C" fn(u64, u64),
    pub node_remove_child: unsafe extern "C" fn(u64, u64),
    pub node_free: unsafe extern "C" fn(u64),
    pub node2d_get_position: unsafe extern "C" fn(u64, *mut f32) -> i32,
    pub node2d_set_position: unsafe extern "C" fn(u64, f32, f32) -> i32,
    pub node3d_get_position: unsafe extern "C" fn(u64, *mut f32) -> i32,
    pub node3d_set_position: unsafe extern "C" fn(u64, f32, f32, f32) -> i32,
}

static API_TABLE: AtomicPtr<GodotApiTable> = AtomicPtr::new(std::ptr::null_mut());

#[no_mangle]
pub extern "C" fn init_godot_rust_api(api: *const GodotApiTable) {
    if !api.is_null() {
        API_TABLE.store(api as *mut GodotApiTable, Ordering::Release);
    }
}

pub fn print(s: &str) {
    let table_ptr = API_TABLE.load(Ordering::Relaxed);
    if !table_ptr.is_null() {
        if let Ok(c_str) = std::ffi::CString::new(s) {
            unsafe {
                ((*table_ptr).print)(c_str.as_ptr() as *const u8);
            }
        }
    }
}

pub fn print_warning(s: &str, func: &str, file: &str, line: i32) {
    let table_ptr = API_TABLE.load(Ordering::Relaxed);
    if !table_ptr.is_null() {
        let cs = std::ffi::CString::new(s).unwrap_or_default();
        let cf = std::ffi::CString::new(func).unwrap_or_default();
        let cfi = std::ffi::CString::new(file).unwrap_or_default();
        unsafe {
            ((*table_ptr).print_warning)(cs.as_ptr() as *const u8, cf.as_ptr() as *const u8, cfi.as_ptr() as *const u8, line);
        }
    }
}

pub fn print_error(s: &str, func: &str, file: &str, line: i32) {
    let table_ptr = API_TABLE.load(Ordering::Relaxed);
    if !table_ptr.is_null() {
        let cs = std::ffi::CString::new(s).unwrap_or_default();
        let cf = std::ffi::CString::new(func).unwrap_or_default();
        let cfi = std::ffi::CString::new(file).unwrap_or_default();
        unsafe {
            ((*table_ptr).print_error)(cs.as_ptr() as *const u8, cf.as_ptr() as *const u8, cfi.as_ptr() as *const u8, line);
        }
    }
}

#[cfg(test)]
mod ffi_tests {
    use super::*;
    use std::sync::atomic::AtomicUsize;

    #[test]
    fn rust_free_instance_clears_instance_binding_before_drop() {
        static EVENTS: Mutex<Vec<&'static str>> = Mutex::new(Vec::new());
        static FREED_OBJ: AtomicUsize = AtomicUsize::new(0);
        static FREED_TOKEN: AtomicUsize = AtomicUsize::new(0);

        struct DropSentinel;
        impl Drop for DropSentinel {
            fn drop(&mut self) {
                EVENTS.lock().unwrap().push("drop_user_data");
            }
        }

        unsafe extern "C" fn mock_free_binding(p_object: GDExtensionObjectPtr, p_token: *mut c_void) {
            FREED_OBJ.store(p_object as usize, Ordering::SeqCst);
            FREED_TOKEN.store(p_token as usize, Ordering::SeqCst);
            EVENTS.lock().unwrap().push("free_binding");
        }

        EVENTS.lock().unwrap().clear();
        let prev = OBJECT_FREE_INSTANCE_BINDING.swap(mock_free_binding as *mut (), Ordering::SeqCst);

        let fake_obj = 0x1234_5678usize as GDExtensionObjectPtr;
        let inst = Box::into_raw(Box::new(RustNodeInstance {
            godot_object: fake_obj,
            class_name: "TestNode",
            class_desc: std::ptr::null(),
            properties: FastLock::new(FxHashMap::default()),
            user_data: ReentrantMutex::new(Some(Box::new(DropSentinel))),
        }));

        unsafe {
            rust_free_instance(std::ptr::null_mut(), inst as GDExtensionClassInstancePtr);
        }

        OBJECT_FREE_INSTANCE_BINDING.store(prev, Ordering::SeqCst);

        assert_eq!(FREED_OBJ.load(Ordering::SeqCst), fake_obj as usize);
        assert_eq!(FREED_TOKEN.load(Ordering::SeqCst), rust_binding_token() as usize);
        assert_eq!(*EVENTS.lock().unwrap(), vec!["free_binding", "drop_user_data"]);
    }

    #[test]
    fn rust_extension_deinitialize_unregisters_in_reverse_order() {
        static UNREGISTERED: Mutex<Vec<usize>> = Mutex::new(Vec::new());

        unsafe extern "C" fn mock_unregister(_lib: GDExtensionClassLibraryPtr, class_name: *const c_void) {
            let sn = *(class_name as *const usize);
            UNREGISTERED.lock().unwrap().push(sn);
        }

        UNREGISTERED.lock().unwrap().clear();
        let prev = CLASSDB_UNREGISTER_CLASS.swap(mock_unregister as *mut (), Ordering::SeqCst);
        {
            let mut classes = REGISTERED_CLASSES.lock().unwrap();
            classes.clear();
            classes.extend_from_slice(&[101, 202, 303]);
        }

        let fake_lib = 0xDEAD_BEEFusize as GDExtensionClassLibraryPtr;
        unsafe {
            rust_extension_deinitialize(fake_lib, GDExtensionInitializationLevel::Scene);
        }

        CLASSDB_UNREGISTER_CLASS.store(prev, Ordering::SeqCst);

        assert_eq!(*UNREGISTERED.lock().unwrap(), vec![303, 202, 101]);
        assert!(REGISTERED_CLASSES.lock().unwrap().is_empty());
    }

    #[test]
    fn generic_prop_set_ptrcall_stores_before_on_property_set() {
        static OBSERVED_BEFORE_HOOK: AtomicBool = AtomicBool::new(false);

        unsafe extern "C" fn mock_from_int(r_dest: *mut c_void, p_src: *const c_void) {
            *(r_dest as *mut u32) = GDEXTENSION_VARIANT_TYPE_INT;
            *((r_dest as *mut u8).add(8) as *mut i64) = *(p_src as *const i64);
        }
        unsafe extern "C" fn mock_new_copy(r_dest: *mut c_void, p_src: *const c_void) {
            std::ptr::copy_nonoverlapping(p_src as *const u8, r_dest as *mut u8, 24);
        }
        fn on_prop_set(inst: &RustNodeInstance, key: usize, _val: GDExtensionConstVariantPtr) -> bool {
            if let Ok(props) = inst.properties.lock() {
                if let Some(vb) = props.get(&key) {
                    let stored_val = unsafe { *(vb.data.as_ptr().add(8) as *const i64) };
                    if stored_val == 777 {
                        OBSERVED_BEFORE_HOOK.store(true, Ordering::SeqCst);
                    }
                }
            }
            true
        }

        OBSERVED_BEFORE_HOOK.store(false, Ordering::SeqCst);
        let prev_ready = TYPE_TABLES_READY.swap(true, Ordering::SeqCst);
        let prev_ctor = unsafe {
            let p = FROM_TYPE_CTORS[GDEXTENSION_VARIANT_TYPE_INT as usize];
            FROM_TYPE_CTORS[GDEXTENSION_VARIANT_TYPE_INT as usize] = Some(mock_from_int);
            p
        };
        let prev_copy = VARIANT_NEW_COPY.swap(mock_new_copy as *mut (), Ordering::SeqCst);

        static HOOK_CHAIN: [fn(&RustNodeInstance, usize, GDExtensionConstVariantPtr) -> bool; 1] = [on_prop_set];
        let desc = RustClassDescriptor {
            name: "PropOrderTest",
            parent: "Node",
            base_godot_class: "Node",
            class_sn: 0,
            parent_sn: 0,
            base_sn: 0,
            notif_fwd: &[],
            notif_rev: &[],
            prop_set_chain: &HOOK_CHAIN,
            virtual_chain: &[],
            factory: None,
        };
        let prop_info = BoundPropInfo {
            name: "score",
            name_sn: 9999,
            prop_type: GDEXTENSION_VARIANT_TYPE_INT,
            setter_name: "set_score",
            getter_name: "get_score",
            default_int: 0,
            default_float: 0.0,
        };
        let inst = RustNodeInstance {
            godot_object: std::ptr::null_mut(),
            class_name: "PropOrderTest",
            class_desc: &desc,
            properties: FastLock::new(FxHashMap::default()),
            user_data: ReentrantMutex::new(None),
        };

        let val: i64 = 777;
        let args = [&val as *const i64 as *const c_void];
        unsafe {
            generic_prop_set_ptrcall(
                &prop_info as *const _ as *mut c_void,
                &inst as *const _ as GDExtensionClassInstancePtr,
                args.as_ptr(),
                std::ptr::null_mut(),
            );
            // Reset stored Variant tag to NIL before Drop since VARIANT_DESTROY is null in unit tests.
            if let Ok(mut props) = inst.properties.lock() {
                for vb in props.values_mut() {
                    *(vb.data.as_mut_ptr() as *mut u32) = GDEXTENSION_VARIANT_TYPE_NIL;
                }
            }
            FROM_TYPE_CTORS[GDEXTENSION_VARIANT_TYPE_INT as usize] = prev_ctor;
        }
        VARIANT_NEW_COPY.store(prev_copy, Ordering::SeqCst);
        TYPE_TABLES_READY.store(prev_ready, Ordering::SeqCst);

        assert!(OBSERVED_BEFORE_HOOK.load(Ordering::SeqCst));
    }
}
