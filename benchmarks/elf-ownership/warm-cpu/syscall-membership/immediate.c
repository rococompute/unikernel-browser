extern value __real_caml_compare(value a, value b);
value __wrap_caml_compare(value a, value b)
{
    if (Is_long(a) && Is_long(b)) {
        intnat left = Long_val(a), right = Long_val(b);
        return Val_int((left > right) - (left < right));
    }
    return __real_caml_compare(a, b);
}
