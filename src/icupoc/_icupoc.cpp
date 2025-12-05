#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include <unicode/msgfmt.h>
#include <unicode/unistr.h>
#include <unicode/fmtable.h>
#include <unicode/locid.h>
#include <unicode/parsepos.h>
#include <unicode/ustring.h>

#include <cstring>

using icu::MessageFormat;
using icu::UnicodeString;
using icu::Formattable;
using icu::Locale;
using icu::FieldPosition;
using icu::StringPiece;

struct MessageFormatObject {
    PyObject_HEAD
    MessageFormat *formatter;
};

static void
MessageFormat_dealloc(MessageFormatObject *self)
{
    delete self->formatter;
    Py_TYPE(self)->tp_free(reinterpret_cast<PyObject *>(self));
}

static PyObject *
MessageFormat_new(PyTypeObject *type, PyObject *args, PyObject *kwds)
{
    auto *self = reinterpret_cast<MessageFormatObject *>(type->tp_alloc(type, 0));
    if (self != nullptr) {
        self->formatter = nullptr;
    }
    return reinterpret_cast<PyObject *>(self);
}

static int
MessageFormat_init(MessageFormatObject *self, PyObject *args, PyObject *kwds)
{
    const char *pattern;
    const char *locale_str = "en_US";
    Py_ssize_t pattern_len;
    UErrorCode status = U_ZERO_ERROR;

    static char *kwlist[] = {const_cast<char *>("pattern"), const_cast<char *>("locale"), nullptr};

    if (!PyArg_ParseTupleAndKeywords(args, kwds, "s#|s", kwlist,
                                     &pattern, &pattern_len, &locale_str)) {
        return -1;
    }

    UnicodeString upattern = UnicodeString::fromUTF8(StringPiece(pattern, pattern_len));
    Locale locale(locale_str);

    self->formatter = new MessageFormat(upattern, locale, status);

    if (U_FAILURE(status)) {
        delete self->formatter;
        self->formatter = nullptr;
        PyErr_Format(PyExc_ValueError, "Failed to create MessageFormat: %s",
                     u_errorName(status));
        return -1;
    }

    return 0;
}

static bool
pyobject_to_formattable(PyObject *obj, Formattable &formattable)
{
    if (PyLong_Check(obj)) {
        long long_val = PyLong_AsLong(obj);
        if (long_val == -1 && PyErr_Occurred()) {
            return false;
        }
        formattable = Formattable(static_cast<int32_t>(long_val));
        return true;
    }

    if (PyUnicode_Check(obj)) {
        const char *str_val = PyUnicode_AsUTF8(obj);
        if (str_val == nullptr) {
            return false;
        }
        UnicodeString ustr = UnicodeString::fromUTF8(str_val);
        formattable = Formattable(ustr);
        return true;
    }

    if (PyFloat_Check(obj)) {
        double dbl_val = PyFloat_AsDouble(obj);
        formattable = Formattable(dbl_val);
        return true;
    }

    PyErr_SetString(PyExc_TypeError, "Parameter values must be int, float, or str");
    return false;
}

static bool
dict_to_parallel_arrays(PyObject *dict, UnicodeString *&names, Formattable *&values, int32_t &count)
{
    if (!PyDict_Check(dict)) {
        PyErr_SetString(PyExc_TypeError, "Argument must be a dictionary");
        return false;
    }

    PyObject *keys = PyDict_Keys(dict);
    if (keys == nullptr) {
        return false;
    }

    count = PyList_Size(keys);
    if (count == 0) {
        Py_DECREF(keys);
        names = nullptr;
        values = nullptr;
        return true;
    }

    std::unique_ptr<UnicodeString[]> names_ptr(new UnicodeString[count]);
    std::unique_ptr<Formattable[]> values_ptr(new Formattable[count]);

    for (int32_t i = 0; i < count; i++) {
        PyObject *key = PyList_GetItem(keys, i);
        PyObject *value = PyDict_GetItem(dict, key);

        const char *key_str = PyUnicode_AsUTF8(key);
        if (key_str == nullptr) {
            Py_DECREF(keys);
            return false;
        }
        names_ptr[i] = UnicodeString::fromUTF8(key_str);

        if (!pyobject_to_formattable(value, values_ptr[i])) {
            Py_DECREF(keys);
            return false;
        }
    }

    Py_DECREF(keys);

    names = names_ptr.release();
    values = values_ptr.release();
    return true;
}

static PyObject *
MessageFormat_format(MessageFormatObject *self, PyObject *args)
{
    PyObject *params_dict;
    UErrorCode status = U_ZERO_ERROR;

    if (!PyArg_ParseTuple(args, "O!", &PyDict_Type, &params_dict)) {
        return nullptr;
    }

    UnicodeString *argumentNames = nullptr;
    Formattable *arguments = nullptr;
    int32_t count = 0;

    if (!dict_to_parallel_arrays(params_dict, argumentNames, arguments, count)) {
        return nullptr;
    }

    std::unique_ptr<UnicodeString[]> names_guard(argumentNames);
    std::unique_ptr<Formattable[]> values_guard(arguments);

    UnicodeString result;

    if (count == 0) {
        FieldPosition field_pos;
        result = self->formatter->format(nullptr, 0, result, field_pos, status);
    } else {
        result = self->formatter->format(argumentNames, arguments, count, result, status);
    }

    if (U_FAILURE(status)) {
        PyErr_Format(PyExc_RuntimeError, "Failed to format message: %s",
                     u_errorName(status));
        return nullptr;
    }

    std::string utf8;
    result.toUTF8String(utf8);
    return PyUnicode_FromString(utf8.c_str());
}

static PyMethodDef MessageFormat_methods[] = {
    {"format", reinterpret_cast<PyCFunction>(MessageFormat_format), METH_VARARGS,
     "Format the message with given parameters"},
    {nullptr}
};

static PyTypeObject MessageFormatType = {
    PyVarObject_HEAD_INIT(nullptr, 0)
    .tp_name = "icupoc._icupoc.MessageFormat",
    .tp_doc = "ICU MessageFormat wrapper",
    .tp_basicsize = sizeof(MessageFormatObject),
    .tp_itemsize = 0,
    .tp_flags = Py_TPFLAGS_DEFAULT,
    .tp_new = MessageFormat_new,
    .tp_init = reinterpret_cast<initproc>(MessageFormat_init),
    .tp_dealloc = reinterpret_cast<destructor>(MessageFormat_dealloc),
    .tp_methods = MessageFormat_methods,
};

struct LocaleObject {
    PyObject_HEAD
    char *locale_id;
};

static void
Locale_dealloc(LocaleObject *self)
{
    PyMem_Free(self->locale_id);
    Py_TYPE(self)->tp_free(reinterpret_cast<PyObject *>(self));
}

static PyObject *
Locale_new(PyTypeObject *type, PyObject *args, PyObject *kwds)
{
    auto *self = reinterpret_cast<LocaleObject *>(type->tp_alloc(type, 0));
    if (self != nullptr) {
        self->locale_id = nullptr;
    }
    return reinterpret_cast<PyObject *>(self);
}

static int
Locale_init(LocaleObject *self, PyObject *args, PyObject *kwds)
{
    const char *locale_id;

    if (!PyArg_ParseTuple(args, "s", &locale_id)) {
        return -1;
    }

    const size_t len = std::strlen(locale_id) + 1;
    self->locale_id = static_cast<char *>(PyMem_Malloc(len));
    if (self->locale_id == nullptr) {
        PyErr_NoMemory();
        return -1;
    }
    std::memcpy(self->locale_id, locale_id, len);

    return 0;
}

static PyObject *
Locale_str(LocaleObject *self)
{
    return PyUnicode_FromString(self->locale_id ? self->locale_id : "");
}

static PyTypeObject LocaleType = {
    PyVarObject_HEAD_INIT(nullptr, 0)
    .tp_name = "icupoc._icupoc.Locale",
    .tp_doc = "ICU Locale wrapper",
    .tp_basicsize = sizeof(LocaleObject),
    .tp_itemsize = 0,
    .tp_flags = Py_TPFLAGS_DEFAULT,
    .tp_new = Locale_new,
    .tp_init = reinterpret_cast<initproc>(Locale_init),
    .tp_dealloc = reinterpret_cast<destructor>(Locale_dealloc),
    .tp_str = reinterpret_cast<reprfunc>(Locale_str),
};

static int
icupoc_exec(PyObject *m)
{
    if (PyType_Ready(&MessageFormatType) < 0) {
        return -1;
    }

    if (PyType_Ready(&LocaleType) < 0) {
        return -1;
    }

    Py_INCREF(&MessageFormatType);
    if (PyModule_AddObject(m, "MessageFormat", reinterpret_cast<PyObject *>(&MessageFormatType)) < 0) {
        Py_DECREF(&MessageFormatType);
        return -1;
    }

    Py_INCREF(&LocaleType);
    if (PyModule_AddObject(m, "Locale", reinterpret_cast<PyObject *>(&LocaleType)) < 0) {
        Py_DECREF(&LocaleType);
        Py_DECREF(&MessageFormatType);
        return -1;
    }

    return 0;
}

static PyModuleDef_Slot icupoc_slots[] = {
    {Py_mod_exec, reinterpret_cast<void *>(icupoc_exec)},
    {0, nullptr}
};

static PyModuleDef icumodule = {
    PyModuleDef_HEAD_INIT,
    .m_name = "_icupoc",
    .m_doc = "ICU MessageFormat bindings",
    .m_size = 0,
    .m_slots = icupoc_slots,
};

PyMODINIT_FUNC
PyInit__icupoc(void)
{
    return PyModuleDef_Init(&icumodule);
}
