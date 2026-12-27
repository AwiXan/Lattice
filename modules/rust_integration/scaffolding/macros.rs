//! Ergonomic macros for registering Godot GDExtension properties, signals, and methods.

use crate::godot_ffi::{GDExtensionClassInstancePtr, GDExtensionObjectPtr, RustNodeInstance};

#[inline(always)]
pub unsafe fn with_instance_user_data<T: 'static, R>(
    instance: GDExtensionClassInstancePtr,
    f: impl FnOnce(&mut T) -> R,
) -> Option<R> {
    if instance.is_null() {
        return None;
    }
    let rust_inst = &*(instance as *const RustNodeInstance);
    rust_inst.user_data.with_lock(|ud| {
        if let Some(ref mut boxed) = *ud {
            if let Some(val) = (**boxed).downcast_mut::<T>() {
                return Some(f(val));
            }
            if let Some(hook) = crate::godot_ffi::get_user_data_downcast_hook() {
                if let Some(ptr) = hook(&mut **boxed, std::any::TypeId::of::<T>()) {
                    let typed_ref = &mut *(ptr as *mut T);
                    return Some(f(typed_ref));
                }
            }
        }
        None
    })
}

#[inline(always)]
pub unsafe fn with_instance_user_data_and_host<T: 'static, R>(
    instance: GDExtensionClassInstancePtr,
    f: impl FnOnce(&mut T, GDExtensionObjectPtr) -> R,
) -> Option<R> {
    if instance.is_null() {
        return None;
    }
    let rust_inst = &*(instance as *const RustNodeInstance);
    let host = rust_inst.godot_object;
    rust_inst.user_data.with_lock(|ud| {
        if let Some(ref mut boxed) = *ud {
            if let Some(val) = (**boxed).downcast_mut::<T>() {
                return Some(f(val, host));
            }
            if let Some(hook) = crate::godot_ffi::get_user_data_downcast_hook() {
                if let Some(ptr) = hook(&mut **boxed, std::any::TypeId::of::<T>()) {
                    let typed_ref = &mut *(ptr as *mut T);
                    return Some(f(typed_ref, host));
                }
            }
        }
        None
    })
}

#[macro_export]
macro_rules! bind_properties {
    ($lib:expr, $class_sn:expr, $( $name:literal : $prop_type:expr ),* $(,)?) => {
        $(
            $crate::godot_ffi::bind_prop($lib, $class_sn, $prop_type, $name);
        )*
    };
}

#[macro_export]
macro_rules! bind_prop {
    ($lib:expr, $class_sn:expr, $prop_type:expr, $name:literal) => {
        $crate::godot_ffi::bind_prop($lib, $class_sn, $prop_type, $name);
    };
    ($lib:expr, $class_sn:expr, $prop_type:expr, $name:literal, $hint:expr, $hint_str:literal) => {
        $crate::godot_ffi::bind_prop_hint($lib, $class_sn, $prop_type, $name, $hint, $hint_str);
    };
}

#[macro_export]
macro_rules! bind_signal {
    ($lib:expr, $class_sn:expr, $sig_name:literal) => {
        $crate::godot_ffi::register_signal($lib, $class_sn, $sig_name, &[]);
    };
    ($lib:expr, $class_sn:expr, $sig_name:literal, [ $( ($arg_type:expr, $arg_name:literal) ),* $(,)? ]) => {
        $crate::godot_ffi::register_signal($lib, $class_sn, $sig_name, &[
            $( ($arg_type, $arg_name) ),*
        ]);
    };
}

#[macro_export]
macro_rules! bind_method {
    // Void method with no arguments
    ($lib:expr, $class_sn:expr, $name:literal, $func:expr) => {
        $crate::godot_ffi::register_method(
            $lib, $class_sn, $name, $func,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL,
            false, $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_NIL, None, &[]
        );
    };
    // Void method with arguments
    ($lib:expr, $class_sn:expr, $name:literal, $func:expr, [ $( ($arg_type:expr, $arg_name:literal) ),* $(,)? ]) => {
        $crate::godot_ffi::register_method(
            $lib, $class_sn, $name, $func,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL,
            false, $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_NIL, None,
            &[ $( ($arg_type, $arg_name) ),* ]
        );
    };
    // Return method with arguments
    ($lib:expr, $class_sn:expr, $name:literal, $func:expr, -> ($ret_type:expr, $ret_class:expr), [ $( ($arg_type:expr, $arg_name:literal) ),* $(,)? ]) => {
        $crate::godot_ffi::register_method(
            $lib, $class_sn, $name, $func,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL,
            true, $ret_type, $ret_class,
            &[ $( ($arg_type, $arg_name) ),* ]
        );
    };
}

#[macro_export]
macro_rules! bind_static_method {
    // Static method without return
    ($lib:expr, $class_sn:expr, $name:literal, $func:expr, [ $( ($arg_type:expr, $arg_name:literal) ),* $(,)? ]) => {
        $crate::godot_ffi::register_method(
            $lib, $class_sn, $name, $func,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL | $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_STATIC,
            false, $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_NIL, None,
            &[ $( ($arg_type, $arg_name) ),* ]
        );
    };
    // Static method with return
    ($lib:expr, $class_sn:expr, $name:literal, $func:expr, -> ($ret_type:expr, $ret_class:expr), [ $( ($arg_type:expr, $arg_name:literal) ),* $(,)? ]) => {
        $crate::godot_ffi::register_method(
            $lib, $class_sn, $name, $func,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL | $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_STATIC,
            true, $ret_type, $ret_class,
            &[ $( ($arg_type, $arg_name) ),* ]
        );
    };
}

#[macro_export]
macro_rules! bind_virtual_method {
    // Void virtual method without arguments
    ($lib:expr, $class_sn:expr, $name:literal) => {
        $crate::godot_ffi::register_virtual_method(
            $lib, $class_sn, $name, false, $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_NIL, None, &[]
        );
        $crate::godot_ffi::register_method(
            $lib, $class_sn, $name, $crate::godot_ffi::generic_void_call,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL | $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_VIRTUAL,
            false, $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_NIL, None, &[]
        );
    };
    // Void virtual method with arguments
    ($lib:expr, $class_sn:expr, $name:literal, [ $( ($arg_type:ident, $arg_name:literal) ),* $(,)? ]) => {
        $crate::godot_ffi::register_virtual_method(
            $lib, $class_sn, $name, false, $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_NIL, None,
            &[ $( ($crate::__variant_type_id!($arg_type), $arg_name) ),* ]
        );
        $crate::godot_ffi::register_method(
            $lib, $class_sn, $name, $crate::godot_ffi::generic_void_call,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL | $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_VIRTUAL,
            false, $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_NIL, None,
            &[ $( ($crate::__variant_type_id!($arg_type), $arg_name) ),* ]
        );
    };
    // Return virtual method with arguments
    ($lib:expr, $class_sn:expr, $name:literal, -> ($ret_type:ident, $ret_class:expr), [ $( ($arg_type:ident, $arg_name:literal) ),* $(,)? ]) => {
        $crate::godot_ffi::register_virtual_method(
            $lib, $class_sn, $name, true, $crate::__variant_type_id!($ret_type), $ret_class,
            &[ $( ($crate::__variant_type_id!($arg_type), $arg_name) ),* ]
        );
        $crate::godot_ffi::register_method(
            $lib, $class_sn, $name, $crate::godot_ffi::generic_nil_call,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL | $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_VIRTUAL,
            true, $crate::__variant_type_id!($ret_type), $ret_class,
            &[ $( ($crate::__variant_type_id!($arg_type), $arg_name) ),* ]
        );
    };
}

#[macro_export]
macro_rules! __variant_type_id {
    (bool) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_BOOL };
    (f32) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_FLOAT };
    (float) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_FLOAT };
    (f64) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_FLOAT };
    (i32) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_INT };
    (int) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_INT };
    (i64) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_INT };
    (u32) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_INT };
    (u64) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_INT };
    (u8) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_INT };
    (vector2) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_VECTOR2 };
    (Vector2) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_VECTOR2 };
    (vector3) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_VECTOR3 };
    (Vector3) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_VECTOR3 };
    (basis) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_BASIS };
    (Basis) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_BASIS };
    (transform3d) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_TRANSFORM3D };
    (Transform3D) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_TRANSFORM3D };
    (string) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_STRING };
    (String) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_STRING };
    (string_name) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_STRING_NAME };
    (StringName) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_STRING_NAME };
    (node_path) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_NODE_PATH };
    (NodePath) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_NODE_PATH };
    (object) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_OBJECT };
    (Object) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_OBJECT };
    (array) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_ARRAY };
    (Array) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_ARRAY };
    (string_array) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_ARRAY };
    (dictionary) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_DICTIONARY };
    (Dictionary) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_DICTIONARY };
    (packed_byte_array) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY };
    (PackedByteArray) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY };
    (packed_int32_array) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY };
    (PackedInt32Array) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY };
    (packed_float32_array) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT32_ARRAY };
    (PackedFloat32Array) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT32_ARRAY };
    (packed_vector2_array) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR2_ARRAY };
    (PackedVector2Array) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR2_ARRAY };
    (packed_vector3_array) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR3_ARRAY };
    (PackedVector3Array) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR3_ARRAY };
    (variant) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_NIL };
    (Variant) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_NIL };
    (void) => { $crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_NIL };
}

#[macro_export]
macro_rules! __default_arg {
    (array) => { std::ptr::null() };
    (Array) => { std::ptr::null() };
    (dictionary) => { std::ptr::null() };
    (Dictionary) => { std::ptr::null() };
    (packed_byte_array) => { &[] as &[u8] };
    (PackedByteArray) => { &[] as &[u8] };
    (packed_int32_array) => { &[] as &[i32] };
    (PackedInt32Array) => { &[] as &[i32] };
    (packed_float32_array) => { &[] as &[f32] };
    (PackedFloat32Array) => { &[] as &[f32] };
    (packed_vector2_array) => { &[] as &[[f32; 2]] };
    (PackedVector2Array) => { &[] as &[[f32; 2]] };
    (packed_vector3_array) => { &[] as &[[f32; 3]] };
    (PackedVector3Array) => { &[] as &[[f32; 3]] };
    (variant) => { std::ptr::null() };
    (Variant) => { std::ptr::null() };
    ($other:ident) => { Default::default() };
}

#[macro_export]
macro_rules! __unpack_arg {
    (bool, $arg:expr) => { $crate::godot_ffi::variant_to_bool($arg) };
    (f32, $arg:expr) => { $crate::godot_ffi::variant_to_float($arg) as f32 };
    (float, $arg:expr) => { $crate::godot_ffi::variant_to_float($arg) as f32 };
    (f64, $arg:expr) => { $crate::godot_ffi::variant_to_float($arg) };
    (i32, $arg:expr) => { $crate::godot_ffi::variant_to_int($arg) as i32 };
    (int, $arg:expr) => { $crate::godot_ffi::variant_to_int($arg) as i32 };
    (i64, $arg:expr) => { $crate::godot_ffi::variant_to_int($arg) };
    (u32, $arg:expr) => { $crate::godot_ffi::variant_to_int($arg) as u32 };
    (u64, $arg:expr) => { $crate::godot_ffi::variant_to_int($arg) as u64 };
    (u8, $arg:expr) => { $crate::godot_ffi::variant_to_int($arg) as u8 };
    (vector2, $arg:expr) => { $crate::godot_ffi::variant_to_vector2($arg) };
    (Vector2, $arg:expr) => { $crate::godot_ffi::variant_to_vector2($arg) };
    (vector3, $arg:expr) => { $crate::godot_ffi::variant_to_vector3($arg) };
    (Vector3, $arg:expr) => { $crate::godot_ffi::variant_to_vector3($arg) };
    (basis, $arg:expr) => { $crate::godot_ffi::variant_to_basis($arg) };
    (Basis, $arg:expr) => { $crate::godot_ffi::variant_to_basis($arg) };
    (transform3d, $arg:expr) => { $crate::godot_ffi::variant_to_transform3d($arg) };
    (Transform3D, $arg:expr) => { $crate::godot_ffi::variant_to_transform3d($arg) };
    (string, $arg:expr) => { $crate::godot_ffi::variant_to_rust_string($arg) };
    (String, $arg:expr) => { $crate::godot_ffi::variant_to_rust_string($arg) };
    (object, $arg:expr) => { $crate::godot_ffi::variant_to_object($arg) };
    (Object, $arg:expr) => { $crate::godot_ffi::variant_to_object($arg) };
    (array, $arg:expr) => { $arg };
    (Array, $arg:expr) => { $arg };
    (dictionary, $arg:expr) => { $arg };
    (Dictionary, $arg:expr) => { $arg };
    (packed_byte_array, $arg:expr) => { $crate::godot_ffi::variant_packed_byte_array_as_slice($arg) };
    (PackedByteArray, $arg:expr) => { $crate::godot_ffi::variant_packed_byte_array_as_slice($arg) };
    (packed_int32_array, $arg:expr) => { $crate::godot_ffi::variant_packed_int32_array_as_slice($arg) };
    (PackedInt32Array, $arg:expr) => { $crate::godot_ffi::variant_packed_int32_array_as_slice($arg) };
    (packed_float32_array, $arg:expr) => { $crate::godot_ffi::variant_packed_float32_array_as_slice($arg) };
    (PackedFloat32Array, $arg:expr) => { $crate::godot_ffi::variant_packed_float32_array_as_slice($arg) };
    (packed_vector2_array, $arg:expr) => { $crate::godot_ffi::variant_packed_vector2_array_as_slice($arg) };
    (PackedVector2Array, $arg:expr) => { $crate::godot_ffi::variant_packed_vector2_array_as_slice($arg) };
    (packed_vector3_array, $arg:expr) => { $crate::godot_ffi::variant_packed_vector3_array_as_slice($arg) };
    (PackedVector3Array, $arg:expr) => { $crate::godot_ffi::variant_packed_vector3_array_as_slice($arg) };
    (variant, $arg:expr) => { $arg };
    (Variant, $arg:expr) => { $arg };
}

#[macro_export]
macro_rules! __pack_return {
    (bool, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_bool($ret, $val) };
    (f32, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_float($ret, $val as f64) };
    (float, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_float($ret, $val as f64) };
    (f64, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_float($ret, $val) };
    (i32, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_int($ret, $val as i64) };
    (int, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_int($ret, $val as i64) };
    (i64, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_int($ret, $val) };
    (u32, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_int($ret, $val as i64) };
    (u64, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_int($ret, $val as i64) };
    (u8, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_int($ret, $val as i64) };
    (vector2, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_vector2($ret, $val) };
    (Vector2, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_vector2($ret, $val) };
    (vector3, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_vector3($ret, $val) };
    (Vector3, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_vector3($ret, $val) };
    (basis, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_basis($ret, &$val) };
    (Basis, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_basis($ret, &$val) };
    (transform3d, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_transform3d($ret, &$val) };
    (Transform3D, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_transform3d($ret, &$val) };
    (string, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_string($ret, &$val) };
    (String, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_string($ret, &$val) };
    (object, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_object($ret, $val) };
    (Object, $ret:expr, $val:expr) => { $crate::godot_ffi::variant_from_object($ret, $val) };
    (array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::variant_from_array($ret);
        for item in $val {
            let mut v = $crate::godot_ffi::VariantBuffer::zeroed();
            $crate::godot_ffi::variant_from_object(v.data.as_mut_ptr() as *mut std::ffi::c_void, item);
            $crate::godot_ffi::array_append($ret, v.data.as_ptr() as $crate::godot_ffi::GDExtensionConstVariantPtr);
        }
    };
    (Array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::variant_from_array($ret);
        for item in $val {
            let mut v = $crate::godot_ffi::VariantBuffer::zeroed();
            $crate::godot_ffi::variant_from_object(v.data.as_mut_ptr() as *mut std::ffi::c_void, item);
            $crate::godot_ffi::array_append($ret, v.data.as_ptr() as $crate::godot_ffi::GDExtensionConstVariantPtr);
        }
    };
    (string_array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::variant_from_array($ret);
        for s in $val {
            let mut v = $crate::godot_ffi::VariantBuffer::zeroed();
            $crate::godot_ffi::variant_from_string(v.data.as_mut_ptr() as *mut std::ffi::c_void, &s);
            $crate::godot_ffi::array_append($ret, v.data.as_ptr() as $crate::godot_ffi::GDExtensionConstVariantPtr);
        }
    };
    (Dictionary, $ret:expr, $val:expr) => {
        $crate::godot_ffi::IntoGodotDictionary::write_to_dictionary_variant($val, $ret);
    };
    (dictionary, $ret:expr, $val:expr) => {
        $crate::godot_ffi::IntoGodotDictionary::write_to_dictionary_variant($val, $ret);
    };
    (packed_byte_array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::variant_from_packed_byte_array($ret, ($val).as_ref());
    };
    (PackedByteArray, $ret:expr, $val:expr) => {
        $crate::godot_ffi::variant_from_packed_byte_array($ret, ($val).as_ref());
    };
    (packed_int32_array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::variant_from_packed_int32_array($ret, ($val).as_ref());
    };
    (PackedInt32Array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::variant_from_packed_int32_array($ret, ($val).as_ref());
    };
    (packed_float32_array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::variant_from_packed_float32_array($ret, ($val).as_ref());
    };
    (PackedFloat32Array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::variant_from_packed_float32_array($ret, ($val).as_ref());
    };
    (packed_vector2_array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::variant_from_packed_vector2_array($ret, ($val).as_ref());
    };
    (PackedVector2Array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::variant_from_packed_vector2_array($ret, ($val).as_ref());
    };
    (packed_vector3_array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::variant_from_packed_vector3_array($ret, ($val).as_ref());
    };
    (PackedVector3Array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::variant_from_packed_vector3_array($ret, ($val).as_ref());
    };
    (void, $ret:expr, $val:expr) => { let _ = ($ret, $val); };
}

#[macro_export]
macro_rules! __unpack_ptr_arg {
    (bool, $ptr:expr, $_buf:expr) => { if $ptr.is_null() { false } else { *($ptr as *const u8) != 0 } };
    (f32, $ptr:expr, $_buf:expr) => { if $ptr.is_null() { 0.0 } else { *($ptr as *const f64) as f32 } };
    (float, $ptr:expr, $_buf:expr) => { if $ptr.is_null() { 0.0 } else { *($ptr as *const f64) as f32 } };
    (f64, $ptr:expr, $_buf:expr) => { if $ptr.is_null() { 0.0 } else { *($ptr as *const f64) } };
    (i32, $ptr:expr, $_buf:expr) => { if $ptr.is_null() { 0 } else { *($ptr as *const i64) as i32 } };
    (int, $ptr:expr, $_buf:expr) => { if $ptr.is_null() { 0 } else { *($ptr as *const i64) as i32 } };
    (i64, $ptr:expr, $_buf:expr) => { if $ptr.is_null() { 0 } else { *($ptr as *const i64) } };
    (u32, $ptr:expr, $_buf:expr) => { if $ptr.is_null() { 0 } else { *($ptr as *const i64) as u32 } };
    (u64, $ptr:expr, $_buf:expr) => { if $ptr.is_null() { 0 } else { *($ptr as *const i64) as u64 } };
    (u8, $ptr:expr, $_buf:expr) => { if $ptr.is_null() { 0 } else { *($ptr as *const i64) as u8 } };
    (vector2, $ptr:expr, $_buf:expr) => { if $ptr.is_null() { [0.0; 2] } else { *($ptr as *const [f32; 2]) } };
    (Vector2, $ptr:expr, $_buf:expr) => { if $ptr.is_null() { [0.0; 2] } else { *($ptr as *const [f32; 2]) } };
    (vector3, $ptr:expr, $_buf:expr) => { if $ptr.is_null() { [0.0; 3] } else { *($ptr as *const [f32; 3]) } };
    (Vector3, $ptr:expr, $_buf:expr) => { if $ptr.is_null() { [0.0; 3] } else { *($ptr as *const [f32; 3]) } };
    (basis, $ptr:expr, $_buf:expr) => {
        if $ptr.is_null() {
            [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]
        } else {
            *($ptr as *const [f32; 9])
        }
    };
    (Basis, $ptr:expr, $_buf:expr) => {
        if $ptr.is_null() {
            [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]
        } else {
            *($ptr as *const [f32; 9])
        }
    };
    (transform3d, $ptr:expr, $_buf:expr) => {
        if $ptr.is_null() {
            [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0]
        } else {
            *($ptr as *const [f32; 12])
        }
    };
    (Transform3D, $ptr:expr, $_buf:expr) => {
        if $ptr.is_null() {
            [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0]
        } else {
            *($ptr as *const [f32; 12])
        }
    };
    (string, $ptr:expr, $_buf:expr) => {
        if $ptr.is_null() { String::new() } else { $crate::godot_ffi::string_ptr_to_rust_string($ptr) }
    };
    (String, $ptr:expr, $_buf:expr) => {
        if $ptr.is_null() { String::new() } else { $crate::godot_ffi::string_ptr_to_rust_string($ptr) }
    };
    (object, $ptr:expr, $_buf:expr) => {
        if $ptr.is_null() { std::ptr::null_mut() } else { *($ptr as *const $crate::godot_ffi::GDExtensionObjectPtr) }
    };
    (Object, $ptr:expr, $_buf:expr) => {
        if $ptr.is_null() { std::ptr::null_mut() } else { *($ptr as *const $crate::godot_ffi::GDExtensionObjectPtr) }
    };
    (array, $ptr:expr, $buf:expr) => {
        {
            if !$ptr.is_null() {
                if let Some(ctor) = $crate::godot_ffi::get_cached_from_type_ctor($crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_ARRAY) {
                    ctor($buf.data.as_mut_ptr() as *mut std::ffi::c_void, $ptr);
                }
            }
            $buf.data.as_ptr() as $crate::godot_ffi::GDExtensionConstVariantPtr
        }
    };
    (Array, $ptr:expr, $buf:expr) => {
        {
            if !$ptr.is_null() {
                if let Some(ctor) = $crate::godot_ffi::get_cached_from_type_ctor($crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_ARRAY) {
                    ctor($buf.data.as_mut_ptr() as *mut std::ffi::c_void, $ptr);
                }
            }
            $buf.data.as_ptr() as $crate::godot_ffi::GDExtensionConstVariantPtr
        }
    };
    (dictionary, $ptr:expr, $buf:expr) => {
        {
            if !$ptr.is_null() {
                if let Some(ctor) = $crate::godot_ffi::get_cached_from_type_ctor($crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_DICTIONARY) {
                    ctor($buf.data.as_mut_ptr() as *mut std::ffi::c_void, $ptr);
                }
            }
            $buf.data.as_ptr() as $crate::godot_ffi::GDExtensionConstVariantPtr
        }
    };
    (Dictionary, $ptr:expr, $buf:expr) => {
        {
            if !$ptr.is_null() {
                if let Some(ctor) = $crate::godot_ffi::get_cached_from_type_ctor($crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_DICTIONARY) {
                    ctor($buf.data.as_mut_ptr() as *mut std::ffi::c_void, $ptr);
                }
            }
            $buf.data.as_ptr() as $crate::godot_ffi::GDExtensionConstVariantPtr
        }
    };
    (packed_byte_array, $ptr:expr, $_buf:expr) => {
        $crate::godot_ffi::packed_byte_array_as_slice($ptr)
    };
    (PackedByteArray, $ptr:expr, $_buf:expr) => {
        $crate::godot_ffi::packed_byte_array_as_slice($ptr)
    };
    (packed_int32_array, $ptr:expr, $_buf:expr) => {
        $crate::godot_ffi::packed_int32_array_as_slice($ptr)
    };
    (PackedInt32Array, $ptr:expr, $_buf:expr) => {
        $crate::godot_ffi::packed_int32_array_as_slice($ptr)
    };
    (packed_float32_array, $ptr:expr, $_buf:expr) => {
        $crate::godot_ffi::packed_float32_array_as_slice($ptr)
    };
    (PackedFloat32Array, $ptr:expr, $_buf:expr) => {
        $crate::godot_ffi::packed_float32_array_as_slice($ptr)
    };
    (packed_vector2_array, $ptr:expr, $_buf:expr) => {
        $crate::godot_ffi::packed_vector2_array_as_slice($ptr)
    };
    (PackedVector2Array, $ptr:expr, $_buf:expr) => {
        $crate::godot_ffi::packed_vector2_array_as_slice($ptr)
    };
    (packed_vector3_array, $ptr:expr, $_buf:expr) => {
        $crate::godot_ffi::packed_vector3_array_as_slice($ptr)
    };
    (PackedVector3Array, $ptr:expr, $_buf:expr) => {
        $crate::godot_ffi::packed_vector3_array_as_slice($ptr)
    };
    (variant, $ptr:expr, $buf:expr) => {
        if $ptr.is_null() {
            $buf.data.as_ptr() as $crate::godot_ffi::GDExtensionConstVariantPtr
        } else {
            $ptr as $crate::godot_ffi::GDExtensionConstVariantPtr
        }
    };
    (Variant, $ptr:expr, $buf:expr) => {
        if $ptr.is_null() {
            $buf.data.as_ptr() as $crate::godot_ffi::GDExtensionConstVariantPtr
        } else {
            $ptr as $crate::godot_ffi::GDExtensionConstVariantPtr
        }
    };
}

#[macro_export]
macro_rules! __pack_ptr_return {
    (bool, $ret:expr, $val:expr) => { *($ret as *mut u8) = if $val { 1 } else { 0 }; };
    (f32, $ret:expr, $val:expr) => { *($ret as *mut f64) = $val as f64; };
    (float, $ret:expr, $val:expr) => { *($ret as *mut f64) = $val as f64; };
    (f64, $ret:expr, $val:expr) => { *($ret as *mut f64) = $val; };
    (i32, $ret:expr, $val:expr) => { *($ret as *mut i64) = $val as i64; };
    (int, $ret:expr, $val:expr) => { *($ret as *mut i64) = $val as i64; };
    (i64, $ret:expr, $val:expr) => { *($ret as *mut i64) = $val; };
    (u32, $ret:expr, $val:expr) => { *($ret as *mut i64) = $val as i64; };
    (u64, $ret:expr, $val:expr) => { *($ret as *mut i64) = $val as i64; };
    (u8, $ret:expr, $val:expr) => { *($ret as *mut i64) = $val as i64; };
    (vector2, $ret:expr, $val:expr) => { *($ret as *mut [f32; 2]) = $val; };
    (Vector2, $ret:expr, $val:expr) => { *($ret as *mut [f32; 2]) = $val; };
    (vector3, $ret:expr, $val:expr) => { *($ret as *mut [f32; 3]) = $val; };
    (Vector3, $ret:expr, $val:expr) => { *($ret as *mut [f32; 3]) = $val; };
    (basis, $ret:expr, $val:expr) => { *($ret as *mut [f32; 9]) = $val; };
    (Basis, $ret:expr, $val:expr) => { *($ret as *mut [f32; 9]) = $val; };
    (transform3d, $ret:expr, $val:expr) => { *($ret as *mut [f32; 12]) = $val; };
    (Transform3D, $ret:expr, $val:expr) => { *($ret as *mut [f32; 12]) = $val; };
    (string, $ret:expr, $val:expr) => { $crate::godot_ffi::write_rust_string_to_godot_string($ret, &$val); };
    (String, $ret:expr, $val:expr) => { $crate::godot_ffi::write_rust_string_to_godot_string($ret, &$val); };
    (object, $ret:expr, $val:expr) => { *($ret as *mut $crate::godot_ffi::GDExtensionObjectPtr) = $val; };
    (Object, $ret:expr, $val:expr) => { *($ret as *mut $crate::godot_ffi::GDExtensionObjectPtr) = $val; };
    (array, $ret:expr, $val:expr) => {
        let mut vb = $crate::godot_ffi::VariantBuffer::zeroed();
        $crate::__pack_return!(array, vb.data.as_mut_ptr() as *mut std::ffi::c_void, $val);
        $crate::godot_ffi::destroy_type_ptr($crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_ARRAY, $ret);
        if let Some(ctor) = $crate::godot_ffi::get_cached_to_type_ctor($crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_ARRAY) {
            ctor($ret, vb.data.as_mut_ptr() as *mut std::ffi::c_void);
        }
    };
    (Array, $ret:expr, $val:expr) => {
        $crate::__pack_ptr_return!(array, $ret, $val);
    };
    (string_array, $ret:expr, $val:expr) => {
        let mut vb = $crate::godot_ffi::VariantBuffer::zeroed();
        $crate::__pack_return!(string_array, vb.data.as_mut_ptr() as *mut std::ffi::c_void, $val);
        $crate::godot_ffi::destroy_type_ptr($crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_ARRAY, $ret);
        if let Some(ctor) = $crate::godot_ffi::get_cached_to_type_ctor($crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_ARRAY) {
            ctor($ret, vb.data.as_mut_ptr() as *mut std::ffi::c_void);
        }
    };
    (Dictionary, $ret:expr, $val:expr) => {
        let mut vb = $crate::godot_ffi::VariantBuffer::zeroed();
        $crate::__pack_return!(Dictionary, vb.data.as_mut_ptr() as *mut std::ffi::c_void, $val);
        $crate::godot_ffi::destroy_type_ptr($crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_DICTIONARY, $ret);
        if let Some(ctor) = $crate::godot_ffi::get_cached_to_type_ctor($crate::godot_ffi::GDEXTENSION_VARIANT_TYPE_DICTIONARY) {
            ctor($ret, vb.data.as_mut_ptr() as *mut std::ffi::c_void);
        }
    };
    (dictionary, $ret:expr, $val:expr) => {
        $crate::__pack_ptr_return!(Dictionary, $ret, $val);
    };
    (packed_byte_array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::packed_byte_array_write_slice($ret, ($val).as_ref());
    };
    (PackedByteArray, $ret:expr, $val:expr) => {
        $crate::godot_ffi::packed_byte_array_write_slice($ret, ($val).as_ref());
    };
    (packed_int32_array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::packed_int32_array_write_slice($ret, ($val).as_ref());
    };
    (PackedInt32Array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::packed_int32_array_write_slice($ret, ($val).as_ref());
    };
    (packed_float32_array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::packed_float32_array_write_slice($ret, ($val).as_ref());
    };
    (PackedFloat32Array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::packed_float32_array_write_slice($ret, ($val).as_ref());
    };
    (packed_vector2_array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::packed_vector2_array_write_slice($ret, ($val).as_ref());
    };
    (PackedVector2Array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::packed_vector2_array_write_slice($ret, ($val).as_ref());
    };
    (packed_vector3_array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::packed_vector3_array_write_slice($ret, ($val).as_ref());
    };
    (PackedVector3Array, $ret:expr, $val:expr) => {
        $crate::godot_ffi::packed_vector3_array_write_slice($ret, ($val).as_ref());
    };
    (void, $ret:expr, $val:expr) => { let _ = ($ret, $val); };
}

#[doc(hidden)]
#[macro_export]
macro_rules! __ptrcall_guard {
    ($args:expr,) => {
        let _ = $args;
    };
    ($args:expr, $($idx:tt),+) => {
        if $args.is_null() {
            return;
        }
    };
}

#[doc(hidden)]
#[macro_export]
macro_rules! __invoke_rust {
    (self_method, $Class:ident, $method:ident, $instance:expr, $($arg:ident),*) => {
        $crate::macros::with_instance_user_data::<$Class, _>($instance, |obj| obj.$method($($arg),*))
    };
    (host_method, $Class:ident, $method:ident, $instance:expr, $($arg:ident),*) => {
        $crate::macros::with_instance_user_data_and_host::<$Class, _>($instance, |obj, host| obj.$method(host, $($arg),*))
    };
    (static_method, $Class:ident, $method:ident, $instance:expr, $($arg:ident),*) => {
        {
            let _ = $instance;
            Some($Class::$method($($arg),*))
        }
    };
}

#[doc(hidden)]
#[macro_export]
macro_rules! __unpack_call_args {
    (strict, $args:expr, $arg_count:expr, $( ($idx:tt, $buf:ident, $arg:ident, $t:ident, $n:literal) ),*) => {
        $(
            let $arg = if $idx == 0 {
                $crate::__unpack_arg!($t, *$args.add($idx))
            } else if $arg_count > $idx {
                $crate::__unpack_arg!($t, *$args.add($idx))
            } else {
                $crate::__default_arg!($t)
            };
        )*
    };
    (defaulted, $args:expr, $arg_count:expr, $( ($idx:tt, $buf:ident, $arg:ident, $t:ident, $n:literal) ),*) => {
        $(
            let $arg = if $args.is_null() || $arg_count <= $idx {
                $crate::__default_arg!($t)
            } else {
                $crate::__unpack_arg!($t, *$args.add($idx))
            };
        )*
    };
}

#[doc(hidden)]
#[macro_export]
macro_rules! __call_guard {
    (strict, $has_ret:expr, $ret:expr, $args:expr, $arg_count:expr, $($idx:tt),+) => {
        if $args.is_null() || $arg_count < 1 {
            if $has_ret && !$ret.is_null() {
                $crate::godot_ffi::variant_new_nil($ret);
            }
            return;
        }
    };
    (strict, $has_ret:expr, $ret:expr, $args:expr, $arg_count:expr,) => {
        let _ = ($has_ret, $ret, $args, $arg_count);
    };
    (defaulted, $has_ret:expr, $ret:expr, $args:expr, $arg_count:expr,) => {
        let _ = ($has_ret, $ret, $args, $arg_count);
    };
    (defaulted, $has_ret:expr, $ret:expr, $args:expr, $arg_count:expr, $($idx:tt),+) => {
        let _ = ($has_ret, $ret);
    };
}

#[doc(hidden)]
#[macro_export]
macro_rules! __bind_method_trampolines {
    (
        @emit
        $lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident,
        $mode:ident, $arity_kind:ident, $flags:expr, $has_ret:expr, $ret_t:ident, $defaults:tt,
        [ $( ($idx:tt, $buf:ident, $arg:ident, $t:ident, $n:literal) ),* ]
    ) => {
        {
            unsafe extern "C" fn __call(
                _method_userdata: *mut std::ffi::c_void,
                instance: $crate::godot_ffi::GDExtensionClassInstancePtr,
                args: *const $crate::godot_ffi::GDExtensionConstVariantPtr,
                arg_count: $crate::godot_ffi::GDExtensionInt,
                ret: $crate::godot_ffi::GDExtensionVariantPtr,
                error: *mut $crate::godot_ffi::GDExtensionCallError,
            ) {
                if !error.is_null() {
                    (*error).error = $crate::godot_ffi::GDEXTENSION_CALL_OK;
                }
                $crate::__call_guard!($arity_kind, $has_ret, ret, args, arg_count, $($idx),*);
                $crate::__unpack_call_args!($arity_kind, args, arg_count, $( ($idx, $buf, $arg, $t, $n) ),*);
                let res = $crate::__invoke_rust!($mode, $Class, $method, instance, $($arg),*);
                if $has_ret {
                    if let Some(val) = res {
                        if !ret.is_null() {
                            $crate::__pack_return!($ret_t, ret, val);
                        }
                    } else if !ret.is_null() {
                        $crate::godot_ffi::variant_new_nil(ret);
                    }
                } else {
                    let _ = (ret, res);
                }
            }

            unsafe extern "C" fn __ptrcall(
                _method_userdata: *mut std::ffi::c_void,
                instance: $crate::godot_ffi::GDExtensionClassInstancePtr,
                args: *const *const std::ffi::c_void,
                ret: *mut std::ffi::c_void,
            ) {
                $crate::__ptrcall_guard!(args, $($idx),*);
                $(
                    let mut $buf = $crate::godot_ffi::VariantBuffer::zeroed();
                    let $arg = $crate::__unpack_ptr_arg!($t, *args.add($idx), &mut $buf);
                )*
                let res = $crate::__invoke_rust!($mode, $Class, $method, instance, $($arg),*);
                if $has_ret {
                    if let Some(val) = res {
                        if !ret.is_null() {
                            $crate::__pack_ptr_return!($ret_t, ret, val);
                        }
                    }
                } else {
                    let _ = (ret, res);
                }
            }

            $crate::__register_trampolines!(
                $lib, $class_sn, $name, __call, __ptrcall, $flags, $has_ret, $ret_t,
                &[ $( ($crate::__variant_type_id!($t), $n) ),* ],
                $defaults
            );
        }
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, $defaults:tt, []) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, strict, $flags, $has_ret, $ret_t, $defaults, [])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, none, [($t0:ident, $n0:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, strict, $flags, $has_ret, $ret_t, none, [(0, _b0, a0, $t0, $n0)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, ($defaults:expr), [($t0:ident, $n0:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, defaulted, $flags, $has_ret, $ret_t, ($defaults), [(0, _b0, a0, $t0, $n0)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, none, [($t0:ident, $n0:literal), ($t1:ident, $n1:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, strict, $flags, $has_ret, $ret_t, none, [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, ($defaults:expr), [($t0:ident, $n0:literal), ($t1:ident, $n1:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, defaulted, $flags, $has_ret, $ret_t, ($defaults), [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, none, [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, strict, $flags, $has_ret, $ret_t, none, [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, ($defaults:expr), [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, defaulted, $flags, $has_ret, $ret_t, ($defaults), [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, none, [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal), ($t3:ident, $n3:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, strict, $flags, $has_ret, $ret_t, none, [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2), (3, _b3, a3, $t3, $n3)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, ($defaults:expr), [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal), ($t3:ident, $n3:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, defaulted, $flags, $has_ret, $ret_t, ($defaults), [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2), (3, _b3, a3, $t3, $n3)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, none, [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal), ($t3:ident, $n3:literal), ($t4:ident, $n4:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, strict, $flags, $has_ret, $ret_t, none, [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2), (3, _b3, a3, $t3, $n3), (4, _b4, a4, $t4, $n4)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, ($defaults:expr), [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal), ($t3:ident, $n3:literal), ($t4:ident, $n4:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, defaulted, $flags, $has_ret, $ret_t, ($defaults), [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2), (3, _b3, a3, $t3, $n3), (4, _b4, a4, $t4, $n4)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, none, [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal), ($t3:ident, $n3:literal), ($t4:ident, $n4:literal), ($t5:ident, $n5:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, strict, $flags, $has_ret, $ret_t, none, [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2), (3, _b3, a3, $t3, $n3), (4, _b4, a4, $t4, $n4), (5, _b5, a5, $t5, $n5)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, ($defaults:expr), [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal), ($t3:ident, $n3:literal), ($t4:ident, $n4:literal), ($t5:ident, $n5:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, defaulted, $flags, $has_ret, $ret_t, ($defaults), [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2), (3, _b3, a3, $t3, $n3), (4, _b4, a4, $t4, $n4), (5, _b5, a5, $t5, $n5)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, none, [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal), ($t3:ident, $n3:literal), ($t4:ident, $n4:literal), ($t5:ident, $n5:literal), ($t6:ident, $n6:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, strict, $flags, $has_ret, $ret_t, none, [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2), (3, _b3, a3, $t3, $n3), (4, _b4, a4, $t4, $n4), (5, _b5, a5, $t5, $n5), (6, _b6, a6, $t6, $n6)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, ($defaults:expr), [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal), ($t3:ident, $n3:literal), ($t4:ident, $n4:literal), ($t5:ident, $n5:literal), ($t6:ident, $n6:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, defaulted, $flags, $has_ret, $ret_t, ($defaults), [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2), (3, _b3, a3, $t3, $n3), (4, _b4, a4, $t4, $n4), (5, _b5, a5, $t5, $n5), (6, _b6, a6, $t6, $n6)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, none, [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal), ($t3:ident, $n3:literal), ($t4:ident, $n4:literal), ($t5:ident, $n5:literal), ($t6:ident, $n6:literal), ($t7:ident, $n7:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, strict, $flags, $has_ret, $ret_t, none, [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2), (3, _b3, a3, $t3, $n3), (4, _b4, a4, $t4, $n4), (5, _b5, a5, $t5, $n5), (6, _b6, a6, $t6, $n6), (7, _b7, a7, $t7, $n7)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, ($defaults:expr), [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal), ($t3:ident, $n3:literal), ($t4:ident, $n4:literal), ($t5:ident, $n5:literal), ($t6:ident, $n6:literal), ($t7:ident, $n7:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, defaulted, $flags, $has_ret, $ret_t, ($defaults), [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2), (3, _b3, a3, $t3, $n3), (4, _b4, a4, $t4, $n4), (5, _b5, a5, $t5, $n5), (6, _b6, a6, $t6, $n6), (7, _b7, a7, $t7, $n7)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, none, [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal), ($t3:ident, $n3:literal), ($t4:ident, $n4:literal), ($t5:ident, $n5:literal), ($t6:ident, $n6:literal), ($t7:ident, $n7:literal), ($t8:ident, $n8:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, strict, $flags, $has_ret, $ret_t, none, [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2), (3, _b3, a3, $t3, $n3), (4, _b4, a4, $t4, $n4), (5, _b5, a5, $t5, $n5), (6, _b6, a6, $t6, $n6), (7, _b7, a7, $t7, $n7), (8, _b8, a8, $t8, $n8)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, ($defaults:expr), [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal), ($t3:ident, $n3:literal), ($t4:ident, $n4:literal), ($t5:ident, $n5:literal), ($t6:ident, $n6:literal), ($t7:ident, $n7:literal), ($t8:ident, $n8:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, defaulted, $flags, $has_ret, $ret_t, ($defaults), [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2), (3, _b3, a3, $t3, $n3), (4, _b4, a4, $t4, $n4), (5, _b5, a5, $t5, $n5), (6, _b6, a6, $t6, $n6), (7, _b7, a7, $t7, $n7), (8, _b8, a8, $t8, $n8)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, none, [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal), ($t3:ident, $n3:literal), ($t4:ident, $n4:literal), ($t5:ident, $n5:literal), ($t6:ident, $n6:literal), ($t7:ident, $n7:literal), ($t8:ident, $n8:literal), ($t9:ident, $n9:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, strict, $flags, $has_ret, $ret_t, none, [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2), (3, _b3, a3, $t3, $n3), (4, _b4, a4, $t4, $n4), (5, _b5, a5, $t5, $n5), (6, _b6, a6, $t6, $n6), (7, _b7, a7, $t7, $n7), (8, _b8, a8, $t8, $n8), (9, _b9, a9, $t9, $n9)])
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, $mode:ident, $flags:expr, $has_ret:expr, $ret_t:ident, ($defaults:expr), [($t0:ident, $n0:literal), ($t1:ident, $n1:literal), ($t2:ident, $n2:literal), ($t3:ident, $n3:literal), ($t4:ident, $n4:literal), ($t5:ident, $n5:literal), ($t6:ident, $n6:literal), ($t7:ident, $n7:literal), ($t8:ident, $n8:literal), ($t9:ident, $n9:literal)]) => {
        $crate::__bind_method_trampolines!(@emit $lib, $class_sn, $Class, $name, $method, $mode, defaulted, $flags, $has_ret, $ret_t, ($defaults), [(0, _b0, a0, $t0, $n0), (1, _b1, a1, $t1, $n1), (2, _b2, a2, $t2, $n2), (3, _b3, a3, $t3, $n3), (4, _b4, a4, $t4, $n4), (5, _b5, a5, $t5, $n5), (6, _b6, a6, $t6, $n6), (7, _b7, a7, $t7, $n7), (8, _b8, a8, $t8, $n8), (9, _b9, a9, $t9, $n9)])
    };
}

#[doc(hidden)]
#[macro_export]
macro_rules! __register_trampolines {
    ($lib:expr, $class_sn:expr, $name:literal, $call:ident, $ptrcall:ident, $flags:expr, $has_ret:expr, $ret_t:ident, $args:expr, none) => {
        $crate::godot_ffi::register_method_with_ptrcall(
            $lib, $class_sn, $name, $call, $ptrcall, $flags,
            $has_ret, $crate::__variant_type_id!($ret_t), None, $args
        );
    };
    ($lib:expr, $class_sn:expr, $name:literal, $call:ident, $ptrcall:ident, $flags:expr, $has_ret:expr, $ret_t:ident, $args:expr, ($defaults:expr)) => {
        $crate::godot_ffi::register_method_full_with_userdata_and_defaults(
            $lib, $class_sn, $name, $call, Some($ptrcall), std::ptr::null_mut(), $flags,
            $has_ret, $crate::__variant_type_id!($ret_t), None, $args, $defaults
        );
    };
}

#[macro_export]
macro_rules! bind_rust_method {
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, self_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL, false, void, none, []
        )
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, -> $ret_t:ident) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, self_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL, true, $ret_t, none, []
        )
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, [ $( ($t:ident, $n:literal) ),* $(,)? ], defaults: $defaults:expr) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, self_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL, false, void, ($defaults), [ $( ($t, $n) ),* ]
        )
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, -> $ret_t:ident, [ $( ($t:ident, $n:literal) ),* $(,)? ], defaults: $defaults:expr) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, self_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL, true, $ret_t, ($defaults), [ $( ($t, $n) ),* ]
        )
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, [ $( ($t:ident, $n:literal) ),* $(,)? ]) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, self_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL, false, void, none, [ $( ($t, $n) ),* ]
        )
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, -> $ret_t:ident, [ $( ($t:ident, $n:literal) ),* $(,)? ]) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, self_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL, true, $ret_t, none, [ $( ($t, $n) ),* ]
        )
    };
}

#[macro_export]
macro_rules! bind_rust_method_host {
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, host_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL, false, void, none, []
        )
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, -> $ret_t:ident) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, host_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL, true, $ret_t, none, []
        )
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, [ $( ($t:ident, $n:literal) ),* $(,)? ], defaults: $defaults:expr) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, host_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL, false, void, ($defaults), [ $( ($t, $n) ),* ]
        )
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, -> $ret_t:ident, [ $( ($t:ident, $n:literal) ),* $(,)? ], defaults: $defaults:expr) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, host_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL, true, $ret_t, ($defaults), [ $( ($t, $n) ),* ]
        )
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, [ $( ($t:ident, $n:literal) ),* $(,)? ]) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, host_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL, false, void, none, [ $( ($t, $n) ),* ]
        )
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, -> $ret_t:ident, [ $( ($t:ident, $n:literal) ),* $(,)? ]) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, host_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL, true, $ret_t, none, [ $( ($t, $n) ),* ]
        )
    };
}

#[macro_export]
macro_rules! bind_rust_static_method {
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, static_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL | $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_STATIC,
            false, void, none, []
        )
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, -> $ret_t:ident) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, static_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL | $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_STATIC,
            true, $ret_t, none, []
        )
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, [ $( ($t:ident, $n:literal) ),* $(,)? ]) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, static_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL | $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_STATIC,
            false, void, none, [ $( ($t, $n) ),* ]
        )
    };
    ($lib:expr, $class_sn:expr, $Class:ident, $name:literal, $method:ident, -> $ret_t:ident, [ $( ($t:ident, $n:literal) ),* $(,)? ]) => {
        $crate::__bind_method_trampolines!(
            $lib, $class_sn, $Class, $name, $method, static_method,
            $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_NORMAL | $crate::godot_ffi::GDEXTENSION_METHOD_FLAG_STATIC,
            true, $ret_t, none, [ $( ($t, $n) ),* ]
        )
    };
}


/// Defines the entry point for a Godot GDExtension dynamic library.
/// Sets the scene-initialization callback to register game classes.
#[macro_export]
macro_rules! godot_init {
    ($init_fn:path) => {
        #[no_mangle]
        pub unsafe extern "C" fn godot_rust_gdextension_entry(
            p_get_proc_address: $crate::godot_ffi::GDExtensionInterfaceGetProcAddress,
            p_library: $crate::godot_ffi::GDExtensionClassLibraryPtr,
            r_initialization: *mut $crate::godot_ffi::GDExtensionInitialization,
        ) -> $crate::godot_ffi::GDExtensionBool {
            $crate::godot_ffi::set_game_init_callback($init_fn);
            $crate::godot_ffi::gdextension_entry(p_get_proc_address, p_library, r_initialization)
        }
    };
    ($init_fn:path, pre_init: $pre_init_fn:path) => {
        #[no_mangle]
        pub unsafe extern "C" fn godot_rust_gdextension_entry(
            p_get_proc_address: $crate::godot_ffi::GDExtensionInterfaceGetProcAddress,
            p_library: $crate::godot_ffi::GDExtensionClassLibraryPtr,
            r_initialization: *mut $crate::godot_ffi::GDExtensionInitialization,
        ) -> $crate::godot_ffi::GDExtensionBool {
            $pre_init_fn();
            $crate::godot_ffi::set_game_init_callback($init_fn);
            $crate::godot_ffi::gdextension_entry(p_get_proc_address, p_library, r_initialization)
        }
    };
}

/// Registers all listed `GodotRustClass` types in order and exports the GDExtension entry point.
#[macro_export]
macro_rules! godot_rust_classes {
    ( $( $Class:ty ),* $(,)? ) => {
        pub unsafe fn register_game_classes(
            library: $crate::godot_ffi::GDExtensionClassLibraryPtr,
        ) {
            let _ = library;
            $(
                $crate::godot_ffi::register_rust_class::<$Class>(library);
            )*
            register_auto_docs();
        }

        $crate::godot_init!(register_game_classes, pre_init: register_auto_method_hashes);
    };
}

/// Registers an enum and its integer constants in Godot ClassDB.
///
/// Usage:
/// ```rust,ignore
/// bind_enum!(library, class_sn, "AttachType", {
///     ANYPUT = 0,
///     INPUT = 1,
///     OUTPUT = 2,
/// });
/// ```
#[macro_export]
macro_rules! bind_enum {
    ($lib:expr, $class_sn:expr, $enum_name:expr, { $($name:ident = $val:expr),* $(,)? }) => {
        $(
            $crate::godot_ffi::register_integer_constant(
                $lib,
                $class_sn,
                $enum_name,
                stringify!($name),
                $val as i64,
                false,
            );
        )*
    };
    ($lib:expr, $class_sn:expr, $enum_name:expr, bitfield: true, { $($name:ident = $val:expr),* $(,)? }) => {
        $(
            $crate::godot_ffi::register_integer_constant(
                $lib,
                $class_sn,
                $enum_name,
                stringify!($name),
                $val as i64,
                true,
            );
        )*
    };
}
