cmake_minimum_required(VERSION 3.25)

if(DCL_DOCKING_IMAGE)
    file(STRINGS "${DCL_MAP}" dock LIMIT_COUNT 1 REGEX "[?]Dock@TDockingAccess@Detail@Dcl@@")
    if(NOT dock)
        message(FATAL_ERROR "${DCL_MAP} does not exercise docking")
    endif()
    file(STRINGS "${DCL_MAP}" catalog LIMIT_COUNT 1 REGEX "[?]GetBuiltinFormComponents@Dcl@@|full_form_components(\.cpp)?\.obj")
    if(catalog)
        message(FATAL_ERROR "${DCL_MAP} retains the full component catalog: ${catalog}")
    endif()
    return()
endif()

# Match the beginning of the decorated function name, before its parameter types.
set(required [[[?]Load@TCompiledFormBuilder@Dcl@@]])
# Class identities are used by graph metadata independently of the implementation.
set(optional_classes
    TActionBandUI TActionBandAccess TActionBarView TActionBarParts TActionBarPeer
    TActionPopupLoop TActionCustomization TActionBarColorMap TActionManager
    TActionClients TActionClientItem TActionBarItem TActionMainMenuBar TCustomActionBar
    TPopupActionBar TCustomizeState TCustomizeDlg
    TWebBrowser TWebBrowserHost TEdgeBrowser TEdgeSession
    TOleFrame TOleContainer TOleSite TDdeDocumentService TDdeService TDdeClientConv TDdeServerConv TDdeClientItem TDdeServerItem
    TPageScroller TPagerAccess TPagerState TNativePagerPeer
    TPopupNotifier TPopupNotifierState TBalloonHint TBalloonHintState
    TMonthCalendar TCalendarAccess TDateTimePicker TDatePickerAccess
    TAnimate TMediaPlayer TMediaAccess TMultimediaApi
    TRibbon TRibbonFrame TRibbonPage TRibbonGroup TRibbonAccess TRibbonApplicationMenuBar TRibbonQuickAccessToolbar
    TScreenTipsManager TScreenTipsPopup
    TDockingAccess TDockGuides TDockTabSet TFloatingDockSite
    TGestureManager TGestureBinding TGestureControlAccess TGestureListView TGesturePreview TGestureRecorder TTouchKeyboard TGestureMaskPresentation)
list(JOIN optional_classes "|" optional_names)
set(optional_owner "(${optional_names})")
set(identity_name "[?]StaticIdentity@${optional_owner}@")
set(forbidden
    [[[?](Run@TFormGraphLoader@Detail@Dcl|NormalizeForm@Dcl|GetDocument@DclForm_GeneratedExample)@]]
    [[[?](GetBuiltinFormComponents@Dcl|Describe@TFormComponentSet@Dcl|PreparePersistent[^@]*@TClassDescriptor@Dcl)@]]
    [[[?][?][$]MakeProperty@]]
    [[[?][^?@$]+@[?][$]TPropertyAdapter@]]
    [[[?][^?@$]+@T(EventDescriptor|PropertyDescriptor|ClassDescriptor|FormClassCatalog|PreparedPropertyValues)@Dcl@@]]
    [[[?][?]0T(ClassDescriptor|PropertyDescriptor|FormClassCatalog)@Dcl@@]]
    [[[?](ParseJson|ReadFormSources|MaterializeOpaque|RawProperty)@]]
    [[[?](GetSource@DclForm_GeneratedExample|DocumentBytes@Detail@DclForm_GeneratedExample)@]]
    [[[?][^?@$]+@T(DesignCommands|NativeDesignInput)@]]
    [[[?](PrepareDesignInvalidation|ProjectDesignActions|InvalidateDesignActions|RelatedDesignActions|BlocksDesignMessage|DesignHit)@]]
    [[[?]Design@TConstructionMode@]]
    [[[?]MouseMessage@TInput@TGestureStroke@]]
    [[[?](DrawDatePicker|DarkDatePickerMessage)@]]
    [[[?][?]__([EF])[?]Current@TDdeService@]]
    [[[?]CreateFullFormComponentSet@Dcl@@]]
    [[[?][^?@$]+@TDesign(Access|Menu|Surface|Plane|Epoch)@]]
    "[?]([^?@$]+@|[?][01])${optional_owner}@"
    [[[?](Paint|Prepare)DesignGrid@Detail@Dcl@@]]
    [[[?]Fault@[?]A[^@]+@Detail@Dcl@@YAXW4TDesignFault@]])
list(JOIN forbidden "|" forbidden_names)

# MSVC map rows contain section:offset, symbol, image address, and an 'f' for functions.
set(row "^[ \t]+[0-9A-Fa-f]+:[0-9A-Fa-f]+[ \t]+")
set(function_address "[ \t]+([0-9A-Fa-f]+)[ \t]+f[ \t]+")
# Reflection is opt-in. Reject its entry points and local statics even when the linker folds a function at a shared address.
file(STRINGS "${DCL_MAP}" descriptor LIMIT_COUNT 1 REGEX "${row}[^ 	]*[?]StaticClass@")
if(descriptor)
    message(FATAL_ERROR "${DCL_MAP} retains class metadata: ${descriptor}")
endif()
file(STRINGS "${DCL_MAP}" candidates
    REGEX "${row}(${required}|${forbidden_names})[^ \t]*${function_address}")
foreach(entry IN LISTS candidates)
    if(entry MATCHES "${row}${required}")
        set(found_required TRUE)
    elseif(NOT entry MATCHES "${row}${identity_name}" AND entry MATCHES "${row}([^ \t]+)${function_address}")
        set(symbol_${CMAKE_MATCH_2} "${CMAKE_MATCH_1}")
        list(APPEND addresses "${CMAKE_MATCH_2}")
    endif()
endforeach()
if(NOT found_required)
    message(FATAL_ERROR "${DCL_MAP} has no compiled form loader entry")
endif()

# An identical COMDAT folded into an allowed function occupies no additional code.
if(addresses)
    list(REMOVE_DUPLICATES addresses)
    list(JOIN addresses "|" address_pattern)
    file(STRINGS "${DCL_MAP}" aliases
        REGEX "${row}[^ \t]+[ \t]+(${address_pattern})[ \t]+f[ \t]+")
    foreach(entry IN LISTS aliases)
        if((entry MATCHES "${row}${identity_name}" OR NOT entry MATCHES "${row}(${forbidden_names})") AND entry MATCHES "${row}[^ \t]+${function_address}")
            list(REMOVE_ITEM addresses "${CMAKE_MATCH_1}")
        endif()
    endforeach()
    foreach(address IN LISTS addresses)
        message(FATAL_ERROR "${DCL_MAP} retains ${symbol_${address}} at ${address}")
    endforeach()
endif()
