#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objbase.h>
#include <commdlg.h>
#include <shellapi.h>
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include "../wm_core.h"
#include "online.h"

namespace {
constexpr int Open=101, Compare=102, WebHome=103, WebCatalog=104, WebProjects=105, WebPilot=106, WebAccount=107, WebPlans=108;
HWND nameLabel, fileBox, openButton, qtyLabel, qtyBox, runButton, resultBox, info;
std::wstring path;
std::wstring wide(const std::string& s) {
    if(s.empty()) return {};
    auto n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0);
    if(!n) return L"无法显示结果：文本不是有效的 UTF-8。";
    std::wstring w(static_cast<size_t>(n),L'\0');
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),w.data(),n);
    return w;
}
std::string utf8(const wchar_t* w){
    const int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,w,-1,nullptr,0,nullptr,nullptr);
    if(n<=1)return {};
    std::string result(static_cast<size_t>(n),'\0');
    if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,w,-1,result.data(),n,nullptr,nullptr))return {};
    result.pop_back();
    return result;
}
struct Output{
    std::string bytes;
    bool failed{};
};
void output(void* ctx,const char* data,size_t n) noexcept {
    auto& a=*static_cast<Output*>(ctx);
    if(a.failed || n>524288-a.bytes.size()){a.failed=true;return;}
    try{a.bytes.append(data,n);}catch(...){a.failed=true;}
}
int run(const std::wstring& file,const wchar_t* kg,std::wstring& result){
    std::unique_ptr<FILE,decltype(&fclose)> in(_wfopen(file.c_str(),L"rb"),fclose);
    if(!in){result=L"无法打开 CSV。请检查文件是否仍在原位置且可读。";return 3;}
    Output out;
    const auto target=utf8(kg);
    int code=wm_compare_file(in.get(),target.c_str(),output,&out);
    if(out.failed){result=L"结果超出显示限制。请拆分 CSV 后重试。";return 3;}
    result=wide(out.bytes);
    return code;
}
std::wstring normalize(const std::wstring& input){
    std::wstring out;out.reserve(input.size()+64);
    for(wchar_t c:input){if(c==L'\n')out.push_back(L'\r'); out.push_back(c);}
    return out;
}
HWND control(HWND root,DWORD ex,const wchar_t* cls,const wchar_t* text,DWORD style,int id=0){
    HWND h=CreateWindowExW(ex,cls,text,WS_CHILD|WS_VISIBLE|style,0,0,1,1,root,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
    if(h)SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
    return h;
}
void choose(HWND root){
    std::vector<wchar_t> file(32768,L'\0');
    OPENFILENAMEW of{};
    of.lStructSize=sizeof of;of.hwndOwner=root;of.lpstrFilter=L"UTF-8 报价 CSV\0*.csv\0所有文件\0*.*\0\0";
    of.lpstrFile=file.data();of.nMaxFile=static_cast<DWORD>(file.size());of.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_EXPLORER;
    if(GetOpenFileNameW(&of)){
        path=file.data();SetWindowTextW(fileBox,path.c_str());EnableWindow(runButton,TRUE);
        SetWindowTextW(info,L"已选 CSV。请填写合格净交付量，再点比价。");
        SetFocus(qtyBox);
    }else if(CommDlgExtendedError()){SetWindowTextW(info,L"打开文件对话框失败。");}
}
void compare(){
    if(path.empty())return;
    wchar_t quantity[64]{};
    GetWindowTextW(qtyBox,quantity,64);
    std::wstring result;
    const int status=run(path,quantity,result);
    SetWindowTextW(resultBox,normalize(result).c_str());
    SendMessageW(resultBox,EM_SETSEL,0,0);
    SendMessageW(resultBox,EM_SCROLLCARET,0,0);
    SetWindowTextW(info,status==0?L"完成：仅比较达标且口径相同的报价。":status==4?L"计算完成，但不能排名。原因见下方。":L"未能比较。请按下方提示检查输入。");
}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
    switch(msg){
    case WM_CREATE:{
        HMENU top=CreateMenu(), tools=CreatePopupMenu();
        AppendMenuW(tools,MF_STRING,WebHome,L"网站首页");
        AppendMenuW(tools,MF_STRING,WebCatalog,L"产业数据库");
        AppendMenuW(tools,MF_STRING,WebPilot,L"中试、询价与报价");
        AppendMenuW(tools,MF_STRING,WebProjects,L"项目报告");
        AppendMenuW(tools,MF_STRING,WebPlans,L"订阅与能力");
        AppendMenuW(tools,MF_STRING,WebAccount,L"账户（系统浏览器）");
        AppendMenuW(top,MF_POPUP,reinterpret_cast<UINT_PTR>(tools),L"在线工作台");SetMenu(h,top);
        nameLabel=control(h,0,L"STATIC",L"报价表（WhaleMind 导出的 UTF-8 CSV）",0);
        fileBox=control(h,WS_EX_CLIENTEDGE,L"EDIT",L"未选择文件",ES_READONLY|ES_AUTOHSCROLL);
        openButton=control(h,0,L"BUTTON",L"选择 CSV",WS_TABSTOP,Open);
        qtyLabel=control(h,0,L"STATIC",L"目标合格净交付（kg）",0);
        qtyBox=control(h,WS_EX_CLIENTEDGE,L"EDIT",L"50",WS_TABSTOP|ES_AUTOHSCROLL);
        SendMessageW(qtyBox,EM_SETLIMITTEXT,32,0);
        runButton=control(h,0,L"BUTTON",L"比价",WS_TABSTOP,Compare);
        EnableWindow(runButton,FALSE);
        info=control(h,0,L"STATIC",L"选择报价 CSV，填写目标合格净交付量，再点比价。",0);
        resultBox=control(h,WS_EX_CLIENTEDGE,L"EDIT",L"在这里查看每公斤合格品成本、达标状态和排序说明。",ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL|WS_TABSTOP);
        SendMessageW(resultBox,EM_SETLIMITTEXT,524288,0);
        return 0;}
    case WM_SIZE:{
        const int x=LOWORD(l),y=HIWORD(l), pad=20, bw=108;
        MoveWindow(nameLabel,pad,18,x-40,20,TRUE);
        MoveWindow(fileBox,pad,45,std::max(80,x-56-bw),29,TRUE);
        MoveWindow(openButton,x-pad-bw,45,bw,29,TRUE);
        MoveWindow(qtyLabel,pad,90,200,22,TRUE);
        MoveWindow(qtyBox,pad+206,84,106,30,TRUE);
        MoveWindow(runButton,pad+327,84,105,30,TRUE);
        MoveWindow(info,pad,127,x-40,23,TRUE);
        MoveWindow(resultBox,pad,153,std::max(80,x-40),std::max(64,y-173),TRUE);
        return 0;}
    case WM_GETMINMAXINFO:
        reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize={520,325};return 0;
    case WM_COMMAND:
        switch(LOWORD(w)){
        case WebHome:OpenWhalePage(h,L"/");return 0;
        case WebCatalog:OpenWhalePage(h,L"/database");return 0;
        case WebPilot:OpenWhalePage(h,L"/pilot-report");return 0;
        case WebProjects:OpenWhalePage(h,L"/workspace");return 0;
        case WebPlans:OpenWhalePage(h,L"/plans");return 0;
        case WebAccount:OpenWhalePage(h,L"/account");return 0;
        default:break;
        }
        if(HIWORD(w)==BN_CLICKED&&LOWORD(w)==Open){choose(h);return 0;}
        if(HIWORD(w)==BN_CLICKED&&LOWORD(w)==Compare){compare();return 0;}
        break;
    case WM_DESTROY: PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,msg,w,l);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int show){
    int argc=0;
    wchar_t** args=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(args && argc>=2 && std::wstring(args[1])==L"--self-test"){
        std::wstring r;
        const int code=argc==3?run(args[2],L"50",r):3;
        LocalFree(args);
        return code==0&&r.find(L"100.00")!=std::wstring::npos&&r.find(L"90.00")!=std::wstring::npos&&r.find(L"未达到")!=std::wstring::npos?0:1;
    }
    if(args)LocalFree(args);
    struct ComScope { HRESULT status=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED); ~ComScope(){if(SUCCEEDED(status))CoUninitialize();} } com;
    const wchar_t* cls=L"WhaleMindQuoteWindow";
    WNDCLASSW wc{};
    wc.lpfnWndProc=proc;wc.hInstance=instance;wc.lpszClassName=cls;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);
    if(!RegisterClassW(&wc))return 1;
    HWND h=CreateWindowExW(WS_EX_CONTROLPARENT,cls,L"WhaleMind｜中试报价比较",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,790,580,nullptr,nullptr,instance,nullptr);
    if(!h)return 1;
    ShowWindow(h,show);UpdateWindow(h);
    MSG msg{};
    BOOL result;
    while((result=GetMessageW(&msg,nullptr,0,0))>0){
        if(!IsDialogMessageW(h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    return result<0?1:static_cast<int>(msg.wParam);
}
