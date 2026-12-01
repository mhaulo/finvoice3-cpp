add_library(finvoice3 STATIC
    src/anypartycommunicationdetails.cpp
    src/anypartydetails.cpp
    src/anypartypostaladdressdetails.cpp
    src/articlegroupidentifier.cpp
    src/attachmentmessagedetails.cpp
    src/attachmentmessageidentifier.cpp
    src/buyercommunicationdetails.cpp
    src/buyerpartydetails.cpp
    src/buyerpostaladdressdetails.cpp
    src/cashdiscountvatdetails.cpp
    src/complextag.cpp
    src/countrycode.cpp
    src/customsinfo.cpp
    src/definitiondetails.cpp
    src/definitionheadertext.cpp
    src/deliverycommunicationdetails.cpp
    src/deliverydetails.cpp
    src/deliverypartydetails.cpp
    src/deliveryperioddetails.cpp
    src/deliverypostaladdressdetails.cpp
    src/destinationname.cpp
    src/directdebitinfo.cpp
    src/discountdetails.cpp
    src/eancode.cpp
    src/electronicaddrid.cpp
    src/epiaccountid.cpp
    src/epiamount.cpp
    src/epibeneficiarypartydetails.cpp
    src/epibfiidentifier.cpp
    src/epibfipartydetails.cpp
    src/epicharge.cpp
    src/epidetails.cpp
    src/epiidentificationdetails.cpp
    src/epipartydetails.cpp
    src/epipaymentinstructiondetails.cpp
    src/epireference.cpp
    src/epiremittanceinfoidentifier.cpp
    src/externalspecificationdetails.cpp
    src/factoringagreementdetails.cpp
    src/factoringpartypostaladdressdetails.cpp
    src/finvoice.cpp
    src/finvoice3.cpp
    src/headervalue.cpp
    src/invoice.cpp
    src/invoicechargedetails.cpp
    src/invoiceclassification.cpp
    src/invoicedetails.cpp
    src/invoicedobjectid.cpp
    src/invoicerecipientcommunicationdetails.cpp
    src/invoicerecipientdetails.cpp
    src/invoicerecipientpartydetails.cpp
    src/invoicerecipientpostaladdressdetails.cpp
    src/invoicerow.cpp
    src/invoicesenderpartydetails.cpp
    src/invoicetypecodefi.cpp
    src/messagedetails.cpp
    src/messagereceiverdetails.cpp
    src/messagesenderdetails.cpp
    src/messagetransmissiondetails.cpp
    src/originalinvoicereference.cpp
    src/origincode.cpp
    src/packagedetails.cpp
    src/partialpaymentdetails.cpp
    src/partyidentifier.cpp
    src/partylegalregid.cpp
    src/paymentcardinfo.cpp
    src/paymentoverduefinedetails.cpp
    src/paymentstatuscode.cpp
    src/paymentstatusdetails.cpp
    src/paymenttermsdetails.cpp
    src/rowanypartydetails.cpp
    src/rowanypartypostaladdressdetails.cpp
    src/rowchargedetails.cpp
    src/rowdefinitiondetails.cpp
    src/rowdefinitionheadertext.cpp
    src/rowdeliverydetails.cpp
    src/rowoverduepaymentdetails.cpp
    src/rowpackagedetails.cpp
    src/rowprogressivediscountdetails.cpp
    src/selleraccountdetails.cpp
    src/selleraccountid.cpp
    src/sellerbic.cpp
    src/sellercommunicationdetails.cpp
    src/sellerinformationdetails.cpp
    src/sellerofficialpostaladdressdetails.cpp
    src/sellerpartydetails.cpp
    src/sellerpostaladdressdetails.cpp
    src/shipmentpartydetails.cpp
    src/shipmentpostaladdressdetails.cpp
    src/simpletag.cpp
    src/specificationdetails.cpp
    src/subinvoicerow.cpp
    src/subrowanypartydetails.cpp
    src/subrowanypartypostaladdressdetails.cpp
    src/subrowdefinitiondetails.cpp
    src/subrowdefinitionheadertext.cpp
    src/subrowdeliverydetails.cpp
    src/subrowoverduepaymentdetails.cpp
    src/subrowpackagedetails.cpp
    src/subrowprogressivediscountdetails.cpp
    src/tag.cpp
    src/transactiondetails.cpp
    src/vatcategorycode.cpp
    src/vatpoint.cpp
    src/vatspecificationdetails.cpp
)
add_library(finvoice3::finvoice3 ALIAS finvoice3)

# Headers are a flat public raw API. Keep compilation units explicitly listed.
file(GLOB FINVOICE3_HEADERS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
target_sources(finvoice3 PRIVATE ${FINVOICE3_HEADERS})
target_compile_features(finvoice3 PUBLIC cxx_std_17)
target_compile_definitions(finvoice3 PRIVATE FINVOICE3_LIBRARY)
target_include_directories(finvoice3
    PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>

    PRIVATE
        ${PROJECT_SOURCE_DIR}/include/finvoice3
        ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(finvoice3 PUBLIC PkgConfig::LIBXMLPP)
set_target_properties(finvoice3 PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
finvoice_enable_sanitizers(finvoice3)

install(TARGETS finvoice3 EXPORT finvoice3Targets ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(FILES ${FINVOICE3_HEADERS} DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/finvoice3")
install(FILES Finvoice3.0.xsd DESTINATION "${CMAKE_INSTALL_DATADIR}/finvoice3")
