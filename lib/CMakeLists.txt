add_library(finvoice3 STATIC
    anypartycommunicationdetails.cpp
    anypartydetails.cpp
    anypartypostaladdressdetails.cpp
    articlegroupidentifier.cpp
    attachmentmessagedetails.cpp
    attachmentmessageidentifier.cpp
    buyercommunicationdetails.cpp
    buyerpartydetails.cpp
    buyerpostaladdressdetails.cpp
    cashdiscountvatdetails.cpp
    complextag.cpp
    countrycode.cpp
    customsinfo.cpp
    definitiondetails.cpp
    definitionheadertext.cpp
    deliverycommunicationdetails.cpp
    deliverydetails.cpp
    deliverypartydetails.cpp
    deliveryperioddetails.cpp
    deliverypostaladdressdetails.cpp
    destinationname.cpp
    directdebitinfo.cpp
    discountdetails.cpp
    eancode.cpp
    electronicaddrid.cpp
    epiaccountid.cpp
    epiamount.cpp
    epibeneficiarypartydetails.cpp
    epibfiidentifier.cpp
    epibfipartydetails.cpp
    epicharge.cpp
    epidetails.cpp
    epiidentificationdetails.cpp
    epipartydetails.cpp
    epipaymentinstructiondetails.cpp
    epireference.cpp
    epiremittanceinfoidentifier.cpp
    externalspecificationdetails.cpp
    factoringagreementdetails.cpp
    factoringpartypostaladdressdetails.cpp
    finvoice.cpp
    finvoice3.cpp
    headervalue.cpp
    invoice.cpp
    invoicechargedetails.cpp
    invoiceclassification.cpp
    invoicedetails.cpp
    invoicedobjectid.cpp
    invoicerecipientcommunicationdetails.cpp
    invoicerecipientdetails.cpp
    invoicerecipientpartydetails.cpp
    invoicerecipientpostaladdressdetails.cpp
    invoicerow.cpp
    invoicesenderpartydetails.cpp
    invoicetypecodefi.cpp
    messagedetails.cpp
    messagereceiverdetails.cpp
    messagesenderdetails.cpp
    messagetransmissiondetails.cpp
    originalinvoicereference.cpp
    origincode.cpp
    packagedetails.cpp
    partialpaymentdetails.cpp
    partyidentifier.cpp
    partylegalregid.cpp
    paymentcardinfo.cpp
    paymentoverduefinedetails.cpp
    paymentstatuscode.cpp
    paymentstatusdetails.cpp
    paymenttermsdetails.cpp
    rowanypartydetails.cpp
    rowanypartypostaladdressdetails.cpp
    rowchargedetails.cpp
    rowdefinitiondetails.cpp
    rowdefinitionheadertext.cpp
    rowdeliverydetails.cpp
    rowoverduepaymentdetails.cpp
    rowpackagedetails.cpp
    rowprogressivediscountdetails.cpp
    selleraccountdetails.cpp
    selleraccountid.cpp
    sellerbic.cpp
    sellercommunicationdetails.cpp
    sellerinformationdetails.cpp
    sellerofficialpostaladdressdetails.cpp
    sellerpartydetails.cpp
    sellerpostaladdressdetails.cpp
    shipmentpartydetails.cpp
    shipmentpostaladdressdetails.cpp
    simpletag.cpp
    specificationdetails.cpp
    subinvoicerow.cpp
    subrowanypartydetails.cpp
    subrowanypartypostaladdressdetails.cpp
    subrowdefinitiondetails.cpp
    subrowdefinitionheadertext.cpp
    subrowdeliverydetails.cpp
    subrowoverduepaymentdetails.cpp
    subrowpackagedetails.cpp
    subrowprogressivediscountdetails.cpp
    tag.cpp
    transactiondetails.cpp
    vatcategorycode.cpp
    vatpoint.cpp
    vatspecificationdetails.cpp
)
add_library(finvoice3::finvoice3 ALIAS finvoice3)

# Headers are a flat public raw API. Keep compilation units explicitly listed.
file(GLOB FINVOICE3_HEADERS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
target_sources(finvoice3 PRIVATE ${FINVOICE3_HEADERS})
target_compile_features(finvoice3 PUBLIC cxx_std_17)
target_compile_definitions(finvoice3 PRIVATE FINVOICE3_LIBRARY)
target_include_directories(finvoice3 PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/finvoice3>"
)
target_link_libraries(finvoice3 PUBLIC PkgConfig::LIBXMLPP)
set_target_properties(finvoice3 PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
finvoice_enable_sanitizers(finvoice3)

install(TARGETS finvoice3 EXPORT finvoice3Targets ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(FILES ${FINVOICE3_HEADERS} DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/finvoice3")
install(FILES Finvoice3.0.xsd DESTINATION "${CMAKE_INSTALL_DATADIR}/finvoice3")
