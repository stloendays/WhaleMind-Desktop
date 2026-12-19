#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <string>
#include "online.h"
#ifdef WM_WEBVIEW
#include <WebView2.h>
#include <wrl.h>
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;
#endif

namespace {
constexpr wchar_t Host[]=L"https://novachem-custom-materials.chattytoffee4.chatgpt.site";
void OpenBrowser(HWND h,const std::wstring& url) {
    auto result=ShellExecuteW(h,L"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
    if(reinterpret_cast<INT_PTR>(result)<=32)MessageBoxW(h,L"无法打开系统浏览器。",L"WhaleMind",MB_OK|MB_ICONWARNING);
}
#ifdef WM_WEBVIEW
constexpr wchar_t OnlineClass[]=L"WhaleMindOnline";
HWND window{},status{},openButton{};
ComPtr<ICoreWebView2Controller> controller;
ComPtr<ICoreWebView2> page;
std::wstring desired;
bool starting{};
EventRegistrationToken navigation{},popup{},permission{};
bool isSite(const std::wstring& url) {
    return url==Host||url.rfind(std::wstring(Host)+L"/",0)==0;
}
bool isWeb(const std::wstring& url) {
    return url.rfind(L"https://",0)==0 && url.find_first_of(L"\r\n")==std::wstring::npos;
}
bool opensExternally(const std::wstring& url) {
    return !isSite(url)||url.rfind(std::wstring(Host)+L"/signin-with-chatgpt",0)==0;
}
void bounds(HWND h){
    RECT r{}; GetClientRect(h,&r);
    MoveWindow(status,12,8,r.right-172,24,TRUE);
    MoveWindow(openButton,r.right-154,4,142,30,TRUE);
    r.top=40;
    if(controller)controller->put_Bounds(r);
}
void fail(HWND h){
    starting=false;
    if(h==window&&IsWindow(h))SetWindowTextW(status,L"内嵌视图未能启动。仍可在浏览器打开；离线比价不受影响。");
}
LRESULT CALLBACK OnlineProc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_CREATE:
        status=CreateWindowExW(0,L"STATIC",L"正在加载 WhaleMind 在线工作台…",WS_VISIBLE|WS_CHILD,0,0,1,1,h,nullptr,nullptr,nullptr);
        openButton=CreateWindowExW(0,L"BUTTON",L"用浏览器打开",WS_VISIBLE|WS_CHILD|WS_TABSTOP,0,0,1,1,h,reinterpret_cast<HMENU>(1),nullptr,nullptr);
        for(HWND c:{status,openButton})SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
        break;
    case WM_SIZE: bounds(h);return 0;
    case WM_COMMAND: if(LOWORD(w)==1){OpenBrowser(h,desired);return 0;}break;
    case WM_CLOSE: ShowWindow(h,SW_HIDE);return 0;
    case WM_DESTROY:
        if(page){page->remove_NavigationStarting(navigation);page->remove_NewWindowRequested(popup);page->remove_PermissionRequested(permission);}
        if(controller)controller->Close();
        page.Reset();controller.Reset();window=nullptr;starting=false;return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
void AttachPage(HWND h){
    if(starting)return;
    starting=true;
    PWSTR local=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,KF_FLAG_DEFAULT,nullptr,&local))){fail(h);return;}
    std::wstring data=std::wstring(local)+L"\\WhaleMind\\WebView2";CoTaskMemFree(local);
    const auto hr=CreateCoreWebView2EnvironmentWithOptions(nullptr,data.c_str(),nullptr,
      Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
       [h](HRESULT err,ICoreWebView2Environment* env)->HRESULT{
        if(h!=window||!IsWindow(h))return S_OK;
        if(FAILED(err)||!env){fail(h);return S_OK;}
        auto result=env->CreateCoreWebView2Controller(h,
         Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
          [h](HRESULT error,ICoreWebView2Controller* value)->HRESULT{
           if(h!=window||!IsWindow(h))return S_OK;
           starting=false;
           if(FAILED(error)||!value){fail(h);return S_OK;}
           controller=value;
           if(FAILED(controller->get_CoreWebView2(&page))||!page){controller->Close();controller.Reset();fail(h);return S_OK;}
           ComPtr<ICoreWebView2Settings> settings;
           if(SUCCEEDED(page->get_Settings(&settings))&&settings){
             settings->put_AreHostObjectsAllowed(FALSE);settings->put_IsWebMessageEnabled(FALSE);settings->put_AreDevToolsEnabled(FALSE);
           }
           page->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
            [h](ICoreWebView2*,ICoreWebView2NavigationStartingEventArgs* a)->HRESULT{
             LPWSTR p=nullptr; if(FAILED(a->get_Uri(&p))||!p){a->put_Cancel(TRUE);return S_OK;}
             std::wstring uri=p;CoTaskMemFree(p);
             if(opensExternally(uri)){
               a->put_Cancel(TRUE);BOOL user=FALSE;a->get_IsUserInitiated(&user);
               if(user&&isWeb(uri))OpenBrowser(h,uri);
             }
             return S_OK;
            }).Get(),&navigation);
           page->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>(
            [h](ICoreWebView2*,ICoreWebView2NewWindowRequestedEventArgs* a)->HRESULT{
             a->put_Handled(TRUE);BOOL user=FALSE;a->get_IsUserInitiated(&user);
             LPWSTR p=nullptr;if(SUCCEEDED(a->get_Uri(&p))&&p){
              std::wstring uri=p;CoTaskMemFree(p);if(user&&isWeb(uri))OpenBrowser(h,uri);
             }
             return S_OK;
            }).Get(),&popup);
           page->add_PermissionRequested(Callback<ICoreWebView2PermissionRequestedEventHandler>(
            [](ICoreWebView2*,ICoreWebView2PermissionRequestedEventArgs* a)->HRESULT{
             a->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);return S_OK;
            }).Get(),&permission);
           SetWindowTextW(status,L"在线工作台 · 资料与网页同步");bounds(h);controller->put_IsVisible(TRUE);page->Navigate(desired.c_str());
           return S_OK;
          }).Get());
        if(FAILED(result))fail(h);
        return S_OK;
       }).Get());
    if(FAILED(hr))fail(h);
}
#endif
}

void OpenWhalePage(HWND parent,const wchar_t* route){
 const std::wstring url=std::wstring(Host)+route;
#ifdef WM_WEBVIEW
 if(std::wstring(route)==L"/account"){OpenBrowser(parent,url);return;}
 desired=url;
 if(!window||!IsWindow(window)){
  WNDCLASSW wc{};wc.lpfnWndProc=OnlineProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=OnlineClass;
  wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
  if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS){OpenBrowser(parent,url);return;}
  window=CreateWindowExW(0,OnlineClass,L"WhaleMind｜在线工作台",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
     CW_USEDEFAULT,CW_USEDEFAULT,1100,770,parent,nullptr,wc.hInstance,nullptr);
  if(!window){OpenBrowser(parent,url);return;}
 }
 ShowWindow(window,SW_SHOW);SetForegroundWindow(window);
 if(page)page->Navigate(desired.c_str());else AttachPage(window);
#else
 OpenBrowser(parent,url);
#endif
}
