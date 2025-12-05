#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include <unicode/msgfmt.h>
#include <unicode/unistr.h>
#include <unicode/fmtable.h>
#include <unicode/locid.h>
#include <unicode/parsepos.h>
#include <unicode/ustring.h>

using icu::MessageFormat;
using icu::UnicodeString;
using icu::Formattable;
using icu::Locale;
using icu::FieldPosition;
using icu::StringPiece;

/* MessageFormat object */
typedef struct {
    PyObject_HEAD
    MessageFormat *formatter;
} MessageFormatObject;

static void
MessageFormat_dealloc(MessageFormatObject *self)
{
    if (self->formatter) {
        delete self->formatter;
    }
    Py_TYPE(self)->tp_free((PyObject *)self);
}

static PyObject *
MessageFormat_new(PyTypeObject *type, PyObject *args, PyObject *kwds)
{
    MessageFormatObject *self;
    self = (MessageFormatObject *)type->tp_alloc(type, 0);
    if (self != NULL) {
        self->formatter = NULL;
    }
    return (PyObject *)self;
}

static int
MessageFormat_init(MessageFormatObject *self, PyObject *args, PyObject *kwds)
{
    const char *pattern;
    const char *locale_str = "en_US";
    Py_ssize_t pattern_len;
    UErrorCode status = U_ZERO_ERROR;

    static char *kwlist[] = {(char *)"pattern", (char *)"locale", NULL};

    if (!PyArg_ParseTupleAndKeywords(args, kwds, "s#|s", kwlist,
                                     &pattern, &pattern_len, &locale_str)) {
        return -1;
    }

    /* Convert pattern to UnicodeString */
    UnicodeString upattern = UnicodeString::fromUTF8(StringPiece(pattern, pattern_len));
    Locale locale(locale_str);

    /* Create MessageFormat */
    self->formatter = new MessageFormat(upattern, locale, status);
    
    if (U_FAILURE(status)) {
        delete self->formatter;
        self->formatter = NULL;
        PyErr_Format(PyExc_ValueError, "Failed to create MessageFormat: %s", 
                     u_errorName(status));
        return -1;
    }

    return 0;
}

/* Helper function to convert Python object to Formattable */
static bool
pyobject_to_formattable(PyObject *obj, Formattable &formattable)
{
    if (PyLong_Check(obj)) {
        long long_val = PyLong_AsLong(obj);
        if (long_val == -1 && PyErr_Occurred()) {
            return false;
        }
        formattable = Formattable((int32_t)long_val);
        return true;
    } else if (PyUnicode_Check(obj)) {
        const char *str_val = PyUnicode_AsUTF8(obj);
        if (str_val == NULL) {
            return false;
        }
        UnicodeString ustr = UnicodeString::fromUTF8(str_val);
        formattable = Formattable(ustr);
        return true;
    } else if (PyFloat_Check(obj)) {
        double dbl_val = PyFloat_AsDouble(obj);
        formattable = Formattable(dbl_val);
        return true;
    } else {
        PyErr_SetString(PyExc_TypeError, "Parameter values must be int, float, or str");
        return false;
    }
}

/* Convert Python dict to parallel arrays of names and Formattable values */
static bool
dict_to_parallel_arrays(PyObject *dict, UnicodeString *&names, Formattable *&values, int32_t &count)
{
    if (!PyDict_Check(dict)) {
        PyErr_SetString(PyExc_TypeError, "Argument must be a dictionary");
        return false;
    }

    PyObject *keys = PyDict_Keys(dict);
    if (keys == NULL) {
        return false;
    }

    count = PyList_Size(keys);
    if (count == 0) {
        Py_DECREF(keys);
        names = NULL;
        values = NULL;
        return true;
    }

    names = new UnicodeString[count];
    values = new Formattable[count];
    
    for (int32_t i = 0; i < count; i++) {
        PyObject *key = PyList_GetItem(keys, i);
        PyObject *value = PyDict_GetItem(dict, key);
        
        // Convert key to UnicodeString
        const char *key_str = PyUnicode_AsUTF8(key);
        if (key_str == NULL) {
            delete[] names;
            delete[] values;
            Py_DECREF(keys);
            return false;
        }
        names[i] = UnicodeString::fromUTF8(key_str);
        
        // Convert value to Formattable
        if (!pyobject_to_formattable(value, values[i])) {
            delete[] names;
            delete[] values;
            Py_DECREF(keys);
            return false;
        }
    }

    Py_DECREF(keys);
    return true;
}

static PyObject *
MessageFormat_format(MessageFormatObject *self, PyObject *args)
{
    PyObject *params_dict;
    UErrorCode status = U_ZERO_ERROR;

    if (!PyArg_ParseTuple(args, "O!", &PyDict_Type, &params_dict)) {
        return NULL;
    }

    UnicodeString *argumentNames = NULL;
    Formattable *arguments = NULL;
    int32_t count = 0;
    
    if (!dict_to_parallel_arrays(params_dict, argumentNames, arguments, count)) {
        return NULL;
    }

    UnicodeString result;

    if (count == 0) {
        /* No parameters - just format the pattern as-is */
        FieldPosition field_pos;
        result = self->formatter->format(NULL, 0, result, field_pos, status);
    } else {
        /* Format with named parameters using parallel arrays */
        result = self->formatter->format(argumentNames, arguments, count, result, status);
        delete[] argumentNames;
        delete[] arguments;
    }

    if (U_FAILURE(status)) {
        PyErr_Format(PyExc_RuntimeError, "Failed to format message: %s", 
                     u_errorName(status));
        return NULL;
    }

    /* Convert result to UTF-8 Python string */
    std::string utf8;
    result.toUTF8String(utf8);
    return PyUnicode_FromString(utf8.c_str());
}

static PyMethodDef MessageFormat_methods[] = {
    {"format", (PyCFunction)MessageFormat_format, METH_VARARGS,
     "Format the message with given parameters"},
    {NULL}
};

static PyTypeObject MessageFormatType = {
    PyVarObject_HEAD_INIT(NULL, 0)
    .tp_name = "icupoc._icu.MessageFormat",
    .tp_doc = "ICU MessageFormat wrapper",
    .tp_basicsize = sizeof(MessageFormatObject),
    .tp_itemsize = 0,
    .tp_flags = Py_TPFLAGS_DEFAULT,
    .tp_new = MessageFormat_new,
    .tp_init = (initproc)MessageFormat_init,
    .tp_dealloc = (destructor)MessageFormat_dealloc,
    .tp_methods = MessageFormat_methods,
};

/* Locale object */
typedef struct {
    PyObject_HEAD
    char *locale_id;
} LocaleObject;

static void
Locale_dealloc(LocaleObject *self)
{
    if (self->locale_id) {
        PyMem_Free(self->locale_id);
    }
    Py_TYPE(self)->tp_free((PyObject *)self);
}

static PyObject *
Locale_new(PyTypeObject *type, PyObject *args, PyObject *kwds)
{
    LocaleObject *self;
    self = (LocaleObject *)type->tp_alloc(type, 0);
    if (self != NULL) {
        self->locale_id = NULL;
    }
    return (PyObject *)self;
}

static int
Locale_init(LocaleObject *self, PyObject *args, PyObject *kwds)
{
    const char *locale_id;

    if (!PyArg_ParseTuple(args, "s", &locale_id)) {
        return -1;
    }

    self->locale_id = (char *)PyMem_Malloc(strlen(locale_id) + 1);
    if (self->locale_id == NULL) {
        PyErr_NoMemory();
        return -1;
    }
    strcpy(self->locale_id, locale_id);

    return 0;
}

static PyObject *
Locale_str(LocaleObject *self)
{
    return PyUnicode_FromString(self->locale_id ? self->locale_id : "");
}

static PyTypeObject LocaleType = {
    PyVarObject_HEAD_INIT(NULL, 0)
    .tp_name = "icupoc._icu.Locale",
    .tp_doc = "ICU Locale wrapper",
    .tp_basicsize = sizeof(LocaleObject),
    .tp_itemsize = 0,
    .tp_flags = Py_TPFLAGS_DEFAULT,
    .tp_new = Locale_new,
    .tp_init = (initproc)Locale_init,
    .tp_dealloc = (destructor)Locale_dealloc,
    .tp_str = (reprfunc)Locale_str,
};

/* Module definition */
static PyModuleDef icumodule = {
    PyModuleDef_HEAD_INIT,
    .m_name = "_icu",
    .m_doc = "ICU MessageFormat bindings",
    .m_size = -1,
};

PyMODINIT_FUNC
PyInit__icu(void)
{
    PyObject *m;

    if (PyType_Ready(&MessageFormatType) < 0)
        return NULL;

    if (PyType_Ready(&LocaleType) < 0)
        return NULL;

    m = PyModule_Create(&icumodule);
    if (m == NULL)
        return NULL;

    Py_INCREF(&MessageFormatType);
    if (PyModule_AddObject(m, "MessageFormat", (PyObject *)&MessageFormatType) < 0) {
        Py_DECREF(&MessageFormatType);
        Py_DECREF(m);
        return NULL;
    }

    Py_INCREF(&LocaleType);
    if (PyModule_AddObject(m, "Locale", (PyObject *)&LocaleType) < 0) {
        Py_DECREF(&LocaleType);
        Py_DECREF(m);
        return NULL;
    }

    return m;
}