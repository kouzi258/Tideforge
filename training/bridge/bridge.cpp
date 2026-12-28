// Local simulation for trusted training scripts only. The production MCP and
// desktop use their own targets. Share the exact Session, visibility, command
// checks, physics and replay writer. Only the return transport is different.
#include "../../src/arena/arena.cpp"
#include <unordered_map>
#include <memory>
#define PY_SSIZE_T_CLEAN
#define Py_LIMITED_API 0x030B0000
#include <Python.h>

namespace {
using namespace forge::arena;
struct Drop { void operator()(PyObject* p)const noexcept{Py_XDECREF(p);} };
using Owned=std::unique_ptr<PyObject,Drop>;
constexpr char label[]="Tideforge.Training.Protocol.1";

struct Table {
    Protocol engine;
    std::unordered_map<std::string,Owned> strings;
    // Keep just small, immutable strings. Return a new reference to callers.
    PyObject* word(const std::string& s){
        if(s.size()<=64){
            auto it=strings.find(s);
            if(it!=strings.end())return Py_NewRef(it->second.get());
            if(strings.size()<1024){
                Owned value(PyUnicode_DecodeUTF8(s.data(),Py_ssize_t(s.size()),"replace"));
                if(!value)return nullptr;
                auto pos=strings.emplace(s,std::move(value));
                return Py_NewRef(pos.first->second.get());
            }
        }
        return PyUnicode_DecodeUTF8(s.data(),Py_ssize_t(s.size()),"replace");
    }

    PyObject* convert(const J& data){
        if(data.is_object()){
            Owned result(PyDict_New());
            if(!result)return nullptr;
            // Iteration is the same ordered map traversal as JSON dump().
            for(auto it=data.cbegin();it!=data.cend();++it){
                Owned k(word(it.key()));
                if(!k)return nullptr;
                Owned x(convert(it.value()));
                if(!x || PyDict_SetItem(result.get(),k.get(),x.get())<0)return nullptr;
            }
            return result.release();
        }
        if(data.is_array()){
            Owned result(PyList_New(Py_ssize_t(data.size())));
            if(!result)return nullptr;
            Py_ssize_t slot=0;
            for(const auto& item:data){
                auto* value=convert(item);
                if(!value || PyList_SetItem(result.get(),slot++,value)<0)return nullptr;
            }
            return result.release();
        }
        if(data.is_string())return word(data.get_ref<const string&>());
        if(data.is_number_unsigned())return PyLong_FromUnsignedLongLong(data.get<J::number_unsigned_t>());
        if(data.is_number_integer())return PyLong_FromLongLong(data.get<J::number_integer_t>());
        if(data.is_number_float()){
            const auto x=data.get<double>();
            if(std::isfinite(x))return PyFloat_FromDouble(x);
            Py_RETURN_NONE;
        }
        if(data.is_boolean())return PyBool_FromLong(data.get<bool>());
        if(data.is_null())Py_RETURN_NONE;
        PyErr_SetString(PyExc_ValueError,"Non-JSON result");
        return nullptr;
    }
};

void dispose(PyObject* wrapper){
    auto* value=static_cast<Table*>(PyCapsule_GetPointer(wrapper,label));
    if(value)delete value;
}
PyObject* createTable(PyObject*,PyObject* dir)try{
    if(!PyUnicode_Check(dir)){PyErr_SetString(PyExc_TypeError,"Expected an absolute directory");return nullptr;}
    Py_ssize_t size=0;
    wchar_t* path=PyUnicode_AsWideCharString(dir,&size);
    if(!path)return nullptr;
    std::unique_ptr<wchar_t,decltype(&PyMem_Free)> raw(path,PyMem_Free);
    const std::wstring folder(path,size_t(size));
    if(folder.find(L'\0')!=std::wstring::npos||!fs::path(folder).is_absolute()){
        PyErr_SetString(PyExc_ValueError,"Expected an absolute directory");
        return nullptr;
    }
    auto table=std::make_unique<Table>();
    table->engine.session.recordPath=folder;
    auto* owned=PyCapsule_New(table.get(),label,dispose);
    if(owned)table.release();
    return owned;
}catch(const std::bad_alloc&){return PyErr_NoMemory();}
catch(const std::exception& e){PyErr_SetString(PyExc_RuntimeError,e.what());return nullptr;}

PyObject* request(PyObject*,PyObject* args)try{
    PyObject* handle=nullptr;
    const char* data=nullptr;
    Py_ssize_t length=0;
    if(!PyArg_ParseTuple(args,"Oy#:request",&handle,&data,&length))return nullptr;
    auto* table=static_cast<Table*>(PyCapsule_GetPointer(handle,label));
    if(!table)return nullptr;
    if(length>maxLine){PyErr_SetString(PyExc_ValueError,"Request exceeds 1 MiB");return nullptr;}
    // Keep the original command parser, validation and engine error responses.
    J answer;
    try{
        auto value=parseMessage(std::string_view(data,size_t(length)));
        answer=table->engine.request(value,true);
    }catch(const Issue& issue){
        answer=issue.json();
    }catch(const J::exception&){
        answer=J{{"ok",false},{"error","parse_error"}};
    }
    return table->convert(answer);
}catch(const std::bad_alloc&){return PyErr_NoMemory();}
catch(const std::exception& e){PyErr_SetString(PyExc_RuntimeError,e.what());return nullptr;}

PyMethodDef methods[]={
    {"new_table",createTable,METH_O,"Make an isolated training table."},
    {"request",request,METH_VARARGS,"Send one engine request."},
    {nullptr,nullptr,0,nullptr}
};
PyModuleDef descriptor={PyModuleDef_HEAD_INIT,"_tideforge_local",nullptr,-1,methods,nullptr,nullptr,nullptr,nullptr};
}
PyMODINIT_FUNC PyInit__tideforge_local(){return PyModule_Create(&descriptor);}
