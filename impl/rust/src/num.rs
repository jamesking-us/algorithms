//! The number types the tracer accepts.
//!
//! Topics are ported from Python, where every integer is the same type. So that a port can keep
//! whatever integer type reads best (`usize` for an index, `i64` for a value that may go
//! negative, `i32` for a literal), every tracer call that takes an integer takes any of them
//! (`Int`), and every call that takes a real takes integers too (`Num`).

/// Any primitive integer. Indices, node numbers and integer values.
pub trait Int: Copy {
    fn to_i64(self) -> i64;
    /// Convert back; used where a call returns a number of the type it was given.
    fn from_i64(value: i64) -> Self;
}

macro_rules! impl_int {
    ($($t:ty),*) => {$(
        impl Int for $t {
            #[inline]
            fn to_i64(self) -> i64 {
                self as i64
            }
            #[inline]
            fn from_i64(value: i64) -> Self {
                value as $t
            }
        }
    )*};
}
impl_int!(i8, i16, i32, i64, isize, u8, u16, u32, u64, usize);

/// Any primitive number: reals, and integers converted to reals.
pub trait Num: Copy {
    fn to_f64(self) -> f64;
}

macro_rules! impl_num {
    ($($t:ty),*) => {$(
        impl Num for $t {
            #[inline]
            fn to_f64(self) -> f64 {
                self as f64
            }
        }
    )*};
}
impl_num!(f32, f64, i8, i16, i32, i64, isize, u8, u16, u32, u64, usize);

/// An integer used as an index into a vector.
#[track_caller]
#[inline]
pub(crate) fn index<I: Int>(i: I) -> usize {
    let value = i.to_i64();
    if value < 0 {
        panic!("index {value} is negative");
    }
    value as usize
}
