#![allow(dead_code)]
#![allow(non_camel_case_types)]
#![allow(non_snake_case)]

#[macro_use]
pub mod macros;
pub mod godot_ffi;

pub use macros::*;
pub use godot_ffi::*;

#[cfg(test)]
mod tests {
    use super::*;
    use std::ffi::c_void;

    #[derive(Default)]
    struct DummyClass {
        val: i32,
    }

    impl DummyClass {
        fn ping(&mut self) {}
        fn add_i32(&mut self, a: i32, b: i32) -> i32 {
            self.val += a + b;
            self.val
        }
        fn host_echo(&mut self, _host: GDExtensionObjectPtr, s: String, flag: bool, v: [f32; 3]) -> [f32; 3] {
            let _ = (s, flag);
            v
        }
        fn host_four(&mut self, _host: GDExtensionObjectPtr, a: u32, b: f64, c: [f32; 2], d: [f32; 12]) {
            let _ = (a, b, c, d);
        }
        fn static_calc(x: f32, y: i64, z: [f32; 9]) -> [f32; 9] {
            let _ = (x, y);
            z
        }
        fn ret_arrays(&mut self) -> Vec<String> {
            vec!["a".to_string()]
        }
        fn take_container(&mut self, arr: GDExtensionConstVariantPtr, dict: GDExtensionConstVariantPtr) -> i32 {
            let _ = (arr, dict);
            self.val
        }
        fn add_with_default(&mut self, delta: i32) -> i32 {
            self.val += delta;
            self.val
        }
        fn set_with_default(&mut self, v: i32) {
            self.val = v;
        }
        fn ret_dict_buf(&mut self) -> VariantBuffer {
            VariantBuffer::zeroed()
        }
        fn echo_dict_ptr(&mut self, dict: GDExtensionConstVariantPtr) -> GDExtensionConstVariantPtr {
            dict
        }
        fn ingest_packed(&mut self, bytes: &[u8], ints: &[i32], floats: &[f32], verts: &[[f32; 3]]) -> i32 {
            (bytes.len() + ints.len() + floats.len() + verts.len()) as i32
        }
    }

    impl GodotRustClass for DummyClass {
        const CLASS_NAME: &'static str = "DummyClass";
        fn register_class(library: GDExtensionClassLibraryPtr) {
            unsafe {
                bind_rust_method!(library, 0, DummyClass, "ping", ping);
                bind_rust_method!(library, 0, DummyClass, "add_i32", add_i32, -> i32, [(i32, "a"), (i32, "b")]);
                bind_rust_method!(library, 0, DummyClass, "add_with_default", add_with_default, -> i32, [(i32, "delta")], defaults: &[]);
                bind_rust_method!(library, 0, DummyClass, "set_with_default", set_with_default, [(i32, "v")], defaults: &[]);
                bind_rust_method!(library, 0, DummyClass, "ret_arrays", ret_arrays, -> string_array);
                bind_rust_method!(library, 0, DummyClass, "ret_dict_buf", ret_dict_buf, -> Dictionary);
                bind_rust_method!(library, 0, DummyClass, "echo_dict_ptr", echo_dict_ptr, -> dictionary, [(Dictionary, "dict")]);
                bind_rust_method!(library, 0, DummyClass, "ingest_packed", ingest_packed, -> i32, [(PackedByteArray, "bytes"), (PackedInt32Array, "ints"), (PackedFloat32Array, "floats"), (PackedVector3Array, "verts")]);
                bind_rust_method!(library, 0, DummyClass, "take_container", take_container, -> i32, [(Array, "arr"), (Dictionary, "dict")]);
                bind_rust_method_host!(library, 0, DummyClass, "host_echo", host_echo, -> Vector3, [(String, "s"), (bool, "flag"), (Vector3, "v")], defaults: &[]);
                bind_rust_method_host!(library, 0, DummyClass, "host_four", host_four, [(u32, "a"), (f64, "b"), (Vector2, "c"), (Transform3D, "d")]);
                bind_rust_static_method!(library, 0, DummyClass, "static_calc", static_calc, -> Basis, [(f32, "x"), (i64, "y"), (Basis, "z")]);
            }
        }
    }

    #[test]
    fn reentrant_mutex_allows_nested_shared_reads_and_sequential_writes() {
        let m = ReentrantMutex::new(10i32);
        m.with_lock(|v| *v += 5);
        let sum = m.with_ref(|outer| {
            m.with_ref(|inner| *outer + *inner)
        });
        assert_eq!(sum, 30);
        assert_eq!(m.try_with_lock(|v| { *v += 7; *v }), Some(22));
        assert_eq!(m.try_with_ref(|v| *v), Some(22));
    }

    #[test]
    fn reentrant_mutex_rejects_same_thread_aliasing_and_recovers() {
        use std::panic::{catch_unwind, AssertUnwindSafe};

        let m = ReentrantMutex::new(10i32);

        // Nested `&mut` borrow on the same thread must panic instead of aliasing.
        let nested_mut = catch_unwind(AssertUnwindSafe(|| {
            m.with_lock(|outer| {
                *outer += 1;
                m.with_lock(|inner| *inner += 2);
            });
        }));
        assert!(nested_mut.is_err());
        assert_eq!(m.with_ref(|v| *v), 11);

        // `&T` borrow while holding `&mut T` on the same thread must panic (and try_with_ref returns None).
        let try_ref_inside_mut = m.with_lock(|_| m.try_with_ref(|v| *v));
        assert_eq!(try_ref_inside_mut, None);

        let ref_inside_mut = catch_unwind(AssertUnwindSafe(|| {
            m.with_lock(|_| {
                let _ = m.with_ref(|v| *v);
            });
        }));
        assert!(ref_inside_mut.is_err());

        // `&mut T` borrow while holding `&T` on the same thread must panic (and try_with_lock returns None).
        let try_mut_inside_ref = m.with_ref(|_| m.try_with_lock(|v| *v));
        assert_eq!(try_mut_inside_ref, None);

        let mut_inside_ref = catch_unwind(AssertUnwindSafe(|| {
            m.with_ref(|_| {
                m.with_lock(|v| *v += 1);
            });
        }));
        assert!(mut_inside_ref.is_err());

        // Lock must remain usable after unwinding.
        m.with_lock(|v| *v += 9);
        assert_eq!(m.with_ref(|v| *v), 20);
    }

    #[test]
    fn variant_buffer_has_8_byte_alignment_and_double_precision_capacity() {
        assert_eq!(std::mem::align_of::<VariantBuffer>(), 8);
        assert!(std::mem::size_of::<VariantBuffer>() >= 48);
        unsafe {
            let ptr = create_nil_variant();
            assert!(!ptr.is_null());
            assert_eq!((ptr as usize) % 8, 0);
        }
    }

    #[test]
    fn into_godot_dictionary_copies_populated_variant() {
        use std::sync::atomic::Ordering;

        unsafe extern "C" fn mock_get_type(p_self: GDExtensionConstVariantPtr) -> u32 {
            *(p_self as *const u32)
        }
        unsafe extern "C" fn mock_new_copy(r_dest: *mut c_void, p_src: *const c_void) {
            std::ptr::copy_nonoverlapping(p_src as *const u8, r_dest as *mut u8, 48);
        }

        let prev_get_type = VARIANT_GET_TYPE.swap(mock_get_type as *mut (), Ordering::SeqCst);
        let prev_new_copy = VARIANT_NEW_COPY.swap(mock_new_copy as *mut (), Ordering::SeqCst);

        let mut src = VariantBuffer::zeroed();
        unsafe {
            *(src.data.as_mut_ptr() as *mut u32) = GDEXTENSION_VARIANT_TYPE_DICTIONARY;
            src.data[8] = 0xAB;
            src.data[9] = 0xCD;

            let mut dst = VariantBuffer::zeroed();
            IntoGodotDictionary::write_to_dictionary_variant(&src, dst.as_mut_ptr());

            assert_eq!(*(dst.data.as_ptr() as *const u32), GDEXTENSION_VARIANT_TYPE_DICTIONARY);
            assert_eq!(dst.data[8], 0xAB);
            assert_eq!(dst.data[9], 0xCD);

            // Reset tags to NIL before Drop since VARIANT_DESTROY is not wired in unit tests.
            *(src.data.as_mut_ptr() as *mut u32) = GDEXTENSION_VARIANT_TYPE_NIL;
            *(dst.data.as_mut_ptr() as *mut u32) = GDEXTENSION_VARIANT_TYPE_NIL;
        }

        VARIANT_GET_TYPE.store(prev_get_type, Ordering::SeqCst);
        VARIANT_NEW_COPY.store(prev_new_copy, Ordering::SeqCst);
    }

    #[test]
    fn fast_lock_and_fxhashmap_work() {
        let lock = FastLock::new(FxHashMap::<usize, i32>::default());
        {
            let mut g = lock.lock().unwrap();
            g.insert(42, 1337);
        }
        let g = lock.lock().unwrap();
        assert_eq!(g.get(&42).copied(), Some(1337));
    }

    #[test]
    fn variant_buffer_zeroed_drops_safely_without_engine() {
        let mut buf = VariantBuffer::zeroed();
        buf.data[0] = 0; // NIL
        drop(buf);
        unsafe {
            variant_destroy(std::ptr::null_mut());
        }
    }

    #[test]
    fn variant_destroy_does_not_overwrite_past_24_byte_variant() {
        #[repr(C, align(8))]
        struct GuardedSlot {
            variant_24: [u8; 24],
            canary: [u8; 24],
        }
        let mut slot = GuardedSlot {
            variant_24: [0u8; 24],
            canary: [0xCC; 24],
        };
        unsafe {
            *(slot.variant_24.as_mut_ptr() as *mut u32) = GDEXTENSION_VARIANT_TYPE_INT;
            variant_destroy(slot.variant_24.as_mut_ptr() as GDExtensionVariantPtr);
            assert_eq!(*(slot.variant_24.as_ptr() as *const u32), GDEXTENSION_VARIANT_TYPE_NIL);
        }
        assert_eq!(slot.canary, [0xCC; 24], "variant_destroy corrupted memory past 24-byte Variant!");
    }

    #[test]
    fn reentrant_mutex_detects_upgrade_under_concurrent_multi_thread_reads() {
        use std::panic::{catch_unwind, AssertUnwindSafe};
        use std::sync::{Arc, Barrier};

        let m = Arc::new(ReentrantMutex::new(42i32));
        let entered = Arc::new(Barrier::new(2));
        let done = Arc::new(Barrier::new(2));

        let m2 = Arc::clone(&m);
        let entered2 = Arc::clone(&entered);
        let done2 = Arc::clone(&done);
        let handle = std::thread::spawn(move || {
            m2.with_ref(|val| {
                assert_eq!(*val, 42);
                entered2.wait();
                done2.wait();
            });
        });

        m.with_ref(|val| {
            assert_eq!(*val, 42);
            // Both threads now hold `with_ref` simultaneously -> multi-reader mode (owner bits == 0).
            entered.wait();
            assert_eq!(m.try_with_lock(|v| *v), None);
            let upgrade = catch_unwind(AssertUnwindSafe(|| {
                m.with_lock(|v| *v += 1);
            }));
            assert!(upgrade.is_err());
            done.wait();
        });

        handle.join().unwrap();
        m.with_lock(|v| *v += 8);
        assert_eq!(m.with_ref(|v| *v), 50);
    }

    #[test]
    fn macro_trampolines_compile_for_dummy_class() {
        // Compile-only verification when library is null (`register_method*` returns early on null fn ptrs).
        DummyClass::register_class(std::ptr::null_mut() as *mut c_void);
    }

    #[test]
    fn packed_array_zero_copy_slice_readers_work() {
        use std::sync::atomic::Ordering;

        struct FakeVec<T>(Vec<T>);

        unsafe extern "C" fn mock_size<T>(
            p_base: GDExtensionTypePtr,
            _p_args: *const GDExtensionConstTypePtr,
            r_ret: GDExtensionTypePtr,
            _arg_count: i32,
        ) {
            let v = &*(p_base as *const FakeVec<T>);
            *(r_ret as *mut i64) = v.0.len() as i64;
        }
        unsafe extern "C" fn mock_idx<T>(p_self: GDExtensionConstTypePtr, idx: GDExtensionInt) -> *const T {
            let v = &*(p_self as *const FakeVec<T>);
            if idx < 0 || (idx as usize) >= v.0.len() {
                std::ptr::null()
            } else {
                v.0.as_ptr().add(idx as usize)
            }
        }

        let pb_sz = PACKED_BYTE_SIZE_METHOD.swap(mock_size::<u8> as *mut (), Ordering::SeqCst);
        let pi_sz = PACKED_INT32_SIZE_METHOD.swap(mock_size::<i32> as *mut (), Ordering::SeqCst);
        let pf_sz = PACKED_FLOAT32_SIZE_METHOD.swap(mock_size::<f32> as *mut (), Ordering::SeqCst);
        let pv_sz = PACKED_VECTOR3_SIZE_METHOD.swap(mock_size::<[f32; 3]> as *mut (), Ordering::SeqCst);

        let pb_ix = PACKED_BYTE_OPERATOR_INDEX_CONST.swap(mock_idx::<u8> as *mut (), Ordering::SeqCst);
        let pi_ix = PACKED_INT32_OPERATOR_INDEX_CONST.swap(mock_idx::<i32> as *mut (), Ordering::SeqCst);
        let pf_ix = PACKED_FLOAT32_OPERATOR_INDEX_CONST.swap(mock_idx::<f32> as *mut (), Ordering::SeqCst);
        let pv_ix = PACKED_VECTOR3_OPERATOR_INDEX_CONST.swap(mock_idx::<[f32; 3]> as *mut (), Ordering::SeqCst);

        let b = FakeVec(vec![1u8, 2, 3, 4]);
        let i = FakeVec(vec![-10i32, 20, 30]);
        let f = FakeVec(vec![1.5f32, -2.5]);
        let v = FakeVec(vec![[1.0f32, 2.0, 3.0], [4.0, 5.0, 6.0]]);
        let empty = FakeVec::<u8>(vec![]);

        unsafe {
            assert_eq!(packed_byte_array_as_slice(&b as *const _ as GDExtensionConstTypePtr), &[1, 2, 3, 4]);
            assert_eq!(packed_byte_array_as_slice(&empty as *const _ as GDExtensionConstTypePtr), &[]);
            assert_eq!(packed_int32_array_as_slice(&i as *const _ as GDExtensionConstTypePtr), &[-10, 20, 30]);
            assert_eq!(packed_float32_array_as_slice(&f as *const _ as GDExtensionConstTypePtr), &[1.5, -2.5]);
            assert_eq!(packed_vector3_array_as_slice(&v as *const _ as GDExtensionConstTypePtr), &[[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]]);
        }

        PACKED_BYTE_SIZE_METHOD.store(pb_sz, Ordering::SeqCst);
        PACKED_INT32_SIZE_METHOD.store(pi_sz, Ordering::SeqCst);
        PACKED_FLOAT32_SIZE_METHOD.store(pf_sz, Ordering::SeqCst);
        PACKED_VECTOR3_SIZE_METHOD.store(pv_sz, Ordering::SeqCst);
        PACKED_BYTE_OPERATOR_INDEX_CONST.store(pb_ix, Ordering::SeqCst);
        PACKED_INT32_OPERATOR_INDEX_CONST.store(pi_ix, Ordering::SeqCst);
        PACKED_FLOAT32_OPERATOR_INDEX_CONST.store(pf_ix, Ordering::SeqCst);
        PACKED_VECTOR3_OPERATOR_INDEX_CONST.store(pv_ix, Ordering::SeqCst);
    }
}
