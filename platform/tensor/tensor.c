/* Dense, row-major, double precision matrix storage for Melody.
   Contiguous row views keep the backing allocation alive. */
#include "melody_plugin.h"
#include <stddef.h>
#include <math.h>
#ifdef MELODY_CUDA
#include <cuda.h>
#include <nvrtc.h>
#endif
static const MelodyAPI* api;
typedef struct { size_t refs; double entries[]; } Storage;
typedef struct { Storage* data; int rows, cols; double* first; } Matrix;

static void drop(void* ptr) {
    Matrix* m=ptr;
    if (!--m->data->refs) free(m->data);
    free(m);
}
static Matrix* get(Value* v) {
    if (v->type!=VAL_HANDLE || v->as.handle.drop!=drop || !v->as.handle.ptr)
        api->error(0,"Expected tensor from this backend");
    return v->as.handle.ptr;
}
static Value* alloc_matrix(int rows,int cols,Matrix* parent,int offset) {
    if (rows<=0 || cols<=0 || (size_t)rows*cols>16777216) api->error(0,"Invalid or oversized tensor");
    Matrix* m=calloc(1,sizeof(*m));
    if (!m) api->error(0,"Tensor allocation failed");
    m->data=parent ? parent->data : calloc(1,sizeof(Storage)+sizeof(double)*(size_t)rows*cols);
    if (!m->data) { free(m); api->error(0,"Tensor allocation failed"); }
    m->data->refs++;
    m->first=parent ? parent->first+(size_t)offset*cols : m->data->entries;
    m->rows=rows; m->cols=cols;
    return api->handle("tensor",m,drop);
}
static Value* matrix(Value** a,int n) {
    Value* x=a[0];
    if (x->type!=VAL_LIST || !x->as.list.count || x->as.list.items[0]->type!=VAL_LIST)
        api->error(0,"Expected nonempty matrix");
    Value* v=alloc_matrix(x->as.list.count,x->as.list.items[0]->as.list.count,NULL,0);
    Matrix* m=get(v);
    for (int r=0;r<m->rows;r++) {
        Value* row=x->as.list.items[r];
        if (row->type!=VAL_LIST || row->as.list.count!=m->cols) api->error(0,"Ragged input");
        for (int c=0;c<m->cols;c++) {
            Value* z=row->as.list.items[c];
            if (z->type!=VAL_INT && z->type!=VAL_FLOAT) api->error(0,"Expected numeric input");
            m->first[r*m->cols+c]=z->type==VAL_INT ? (double)z->as.integer : z->as.floating;
        }
    }
    return v;
}
static Value* rows(Value** a,int n) {
    Matrix* m=get(a[0]);
    if (a[1]->type!=VAL_INT || a[2]->type!=VAL_INT ||
        a[1]->as.integer<0 || a[2]->as.integer>m->rows || a[1]->as.integer>=a[2]->as.integer)
        api->error(0,"Invalid row interval");
    return alloc_matrix((int)(a[2]->as.integer-a[1]->as.integer),m->cols,m,(int)a[1]->as.integer);
}
static Value* data(Value** a,int n) {
    Matrix* m=get(a[0]);
    Value* result=api->list();
    for (int r=0;r<m->rows;r++) {
        Value* row=api->list();
        for (int c=0;c<m->cols;c++) api->append(row,api->floating(m->first[r*m->cols+c]));
        api->append(result,row);
    }
    return result;
}
static void cpu(const Matrix* x,const Matrix* y,Matrix* z) {
    for (int i=0;i<x->rows;i++)
        for (int k=0;k<x->cols;k++) {
            double* restrict out=z->first+i*y->cols;
            const double* restrict row=y->first+k*y->cols;
            double a=x->first[i*x->cols+k];
            for (int j=0;j<y->cols;j++) out[j]+=a*row[j];
        }
}
#ifdef MELODY_CUDA
/* Compile our own kernel once for the current device. No ML framework. */
static CUcontext context;
static CUfunction kernel;
static CUmodule module;
static void shutdown_cuda(void) {
    if (context) cuCtxDestroy(context);
}
static void init_cuda(void) {
    if (kernel) return;
    const char* src=
        "extern \"C\" __global__ void product(double* x,double* y,double* z,int m,int p,int n){"
        "int id=blockIdx.x*blockDim.x+threadIdx.x;if(id>=m*n)return;"
        "int i=id/n,j=id%n;double sum=0;"
        "for(int k=0;k<p;k++)sum+=x[i*p+k]*y[k*n+j];z[id]=sum;}";
    nvrtcProgram prog;
    if (nvrtcCreateProgram(&prog,src,"product.cu",0,NULL,NULL)!=NVRTC_SUCCESS)
        api->error(0,"Cannot create CUDA program");
    size_t len=0;
    char* ptx=NULL;
    int failed=nvrtcCompileProgram(prog,0,NULL) || nvrtcGetPTXSize(prog,&len) ||
               !(ptx=malloc(len)) || nvrtcGetPTX(prog,ptx);
    nvrtcDestroyProgram(&prog);
    CUdevice dev;
    if (failed || cuInit(0) || cuDeviceGet(&dev,0) || cuCtxCreate(&context,0,dev) ||
        cuModuleLoadData(&module,ptx) || cuModuleGetFunction(&kernel,module,"product")) {
        free(ptx);
        shutdown_cuda(); context=NULL; kernel=NULL;
        api->error(0,"CUDA initialization failed. Check toolkit and driver.");
    }
    free(ptx);
    atexit(shutdown_cuda);
}
static void gpu(Matrix* x,Matrix* y,Matrix* z) {
    init_cuda();
    size_t a=sizeof(double)*x->rows*x->cols,b=sizeof(double)*y->rows*y->cols,c=sizeof(double)*z->rows*z->cols;
    CUdeviceptr dx=0,dy=0,dz=0;
    void* args[]={&dx,&dy,&dz,&x->rows,&x->cols,&y->cols};
    int failed=cuCtxSetCurrent(context) || cuMemAlloc(&dx,a) || cuMemAlloc(&dy,b) ||
        cuMemAlloc(&dz,c) || cuMemcpyHtoD(dx,x->first,a) || cuMemcpyHtoD(dy,y->first,b) ||
        cuLaunchKernel(kernel,(z->rows*z->cols+255)/256,1,1,256,1,1,0,NULL,args,NULL) ||
        cuMemcpyDtoH(z->first,dz,c);
    if (dx) cuMemFree(dx);
    if (dy) cuMemFree(dy);
    if (dz) cuMemFree(dz);
    if (failed) api->error(0,"CUDA matrix multiplication failed");
}
#endif
static Value* matmul(Value** a,int n) {
    Matrix* x=get(a[0]); Matrix* y=get(a[1]);
    if (x->cols!=y->rows) api->error(0,"Incompatible tensor shapes");
    Value* out=alloc_matrix(x->rows,y->cols,NULL,0);
    if (n==3 && a[2]->type!=VAL_BOOL) api->error(0,"Expected GPU flag");
    if (n==3 && a[2]->as.boolean) {
#ifdef MELODY_CUDA
        gpu(x,y,get(out));
#else
        api->error(0,"Rebuild the tensor extension with CUDA");
#endif
    } else cpu(x,y,get(out));
    return out;
}
MDY_EXPORT Value* melody_plugin_v1(const MelodyAPI* host) {
    if (host->version!=1 || host->value_size!=sizeof(Value)) host->error(0,"Tensor ABI mismatch");
    api=host;
    Value* m=api->dict();
#define ADD(f,min,max) api->set(m,api->string(#f),api->function(#f,f,min,max))
    ADD(matrix,1,1); ADD(rows,3,3); ADD(data,1,1); ADD(matmul,2,3);
    return m;
}
